// Automated tests for the game list. Each test writes its own games.txt in a temporary
// folder, so the real cpp/games.txt is never used. IDs such as S7 are rules in
// docs/specs/game-list.md.

#include "tracker.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <sddl.h>

#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace
{

namespace fs = std::filesystem;

const std::string title = "Game Performance Tracker\n";

int passed = 0;
int failed = 0;

struct Result
{
    int exitCode;
    std::string out;
    std::string err;
};

Result run(const fs::path& file)
{
    std::ostringstream out;
    std::ostringstream err;
    const int exitCode = runTracker(file, out, err);
    return {exitCode, out.str(), err.str()};
}

void write(const fs::path& file, std::string_view contents)
{
    std::ofstream stream(file, std::ios::binary); // Binary keeps line endings exactly as given.
    stream.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    stream.close();
    if (!stream)
        throw std::runtime_error("couldn't write the test file");
}

// Creates a file that nobody may read the contents of.
void writeUnreadable(const fs::path& file)
{
    // Deny everyone "read data" (0x1), then allow everything else, so the file can still be deleted.
    SECURITY_ATTRIBUTES security{sizeof(security), nullptr, FALSE};
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:(D;;0x1;;;WD)(A;;FA;;;WD)", SDDL_REVISION_1,
                                                              &security.lpSecurityDescriptor, nullptr))
        throw std::runtime_error("couldn't set up the unreadable test file");
    const HANDLE handle = CreateFileW(file.c_str(), GENERIC_WRITE, 0, &security, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    LocalFree(security.lpSecurityDescriptor);
    if (handle == INVALID_HANDLE_VALUE)
        throw std::runtime_error("couldn't create the unreadable test file");
    CloseHandle(handle);
}

void check(const std::string& name, bool ok, const Result& result)
{
    std::cout << (ok ? "PASS  " : "FAIL  ") << name << '\n';
    if (ok)
    {
        ++passed;
        return;
    }
    ++failed;
    std::cout << "      exit code: " << result.exitCode << "\n      output: " << result.out
              << "\n      errors: " << result.err << '\n';
}

// Expects these names to load, with exactly these warnings.
void expectLoaded(const std::string& name, const fs::path& file, std::string_view contents, int count,
                  const std::string& names, const std::string& warnings = "")
{
    write(file, contents);
    const Result result = run(file);
    const std::string expected = title + std::format("Games in list: {}\n", count) + names;
    check(name, result.exitCode == 0 && result.out == expected && result.err == warnings, result);
}

// Expects a stop: exit code 1, only the title as output, and an error with the reason and path.
void expectStop(const std::string& name, const fs::path& file, const std::string& reason, const std::string& warnings = "")
{
    const std::u8string utf8Path = file.u8string(); // The program writes paths as UTF-8.
    const std::string path(utf8Path.begin(), utf8Path.end());
    const Result result = run(file);
    const bool ok = result.exitCode == 1 && result.out == title && result.err.starts_with(warnings + "Error: ")
        && result.err.find(reason) != std::string::npos && result.err.find(path) != std::string::npos;
    check(name, ok, result);
}

void testLines(const fs::path& file)
{
    expectLoaded("S5: names load in file order, as written", file, "b.exe\nA.EXE\n", 2, "b.exe\nA.EXE\n");
    expectLoaded("S7: a name without .exe is skipped", file, "a.exe\nmarvel\nb.exe\n", 2, "a.exe\nb.exe\n",
                 "Warning: Line 2 skipped: \"marvel\": it doesn't end in .exe.\n");
    expectLoaded("S7: a path is skipped", file, "C:\\Games\\a.exe\nb.exe\n", 1, "b.exe\n",
                 "Warning: Line 1 skipped: \"C:\\Games\\a.exe\": a file name can't contain :.\n");
    for (const char character : std::string_view("\\/:*?\"<>|"))
    {
        expectLoaded(std::format("S7: a name with {} is skipped", character), file, std::format("a{}.exe\nb.exe\n", character), 1,
                     "b.exe\n",
                     std::format("Warning: Line 1 skipped: \"a{0}.exe\": a file name can't contain {0}.\n", character));
    }
    expectLoaded("S7: a control character is skipped and shown as a code", file, "a\x1B.exe\nb.exe\n", 1, "b.exe\n",
                 "Warning: Line 1 skipped: \"a\\x1B.exe\": it contains a control character.\n");
    for (const auto& [bytes, code] : {std::pair<std::string, std::string>{"\x7F", "\\x7F"}, {"\xC2\x80", "\\xC2\\x80"}, {"\xC2\x9F", "\\xC2\\x9F"}})
    {
        expectLoaded(std::format("S7: control character {} is skipped and shown as a code", code), file, "a" + bytes + ".exe\nb.exe\n",
                     1, "b.exe\n", std::format("Warning: Line 1 skipped: \"a{}.exe\": it contains a control character.\n", code));
    }
    expectLoaded("S7: the character after the last control character is allowed", file, "a\xC2\xA0" "b.exe\n", 1,
                 "a\xC2\xA0" "b.exe\n");
    expectLoaded("S7: line numbers count blank lines and comments", file, "\n# note\nbad\na.exe\n", 1, "a.exe\n",
                 "Warning: Line 3 skipped: \"bad\": it doesn't end in .exe.\n");
    expectLoaded("S8: spaces and tabs around a name are removed", file, " \ta.exe\t \n", 1, "a.exe\n");
    expectLoaded("S8: blank lines are ignored", file, "\na.exe\n \t\nb.exe\n", 2, "a.exe\nb.exe\n");
    expectLoaded("S8: the first duplicate is kept", file, "Game.exe\ngame.EXE\nGame.exe\n", 1, "Game.exe\n");
    expectLoaded("S8: duplicates can differ in the case of an accented letter", file, "\xC3\x89.exe\n\xC3\xA9.exe\n", 1,
                 "\xC3\x89.exe\n");
    expectLoaded("S9: comments are ignored, also after spaces", file, "# a: b\n \t#c.exe\na.exe\n", 1, "a.exe\n");
    expectLoaded("S9: # later in a line isn't a comment", file, "a.exe # main\nb.exe\n", 1, "b.exe\n",
                 "Warning: Line 1 skipped: \"a.exe # main\": it doesn't end in .exe.\n");
}

void testEncodings(const fs::path& file)
{
    expectLoaded("S10: a byte order mark is ignored", file, "\xEF\xBB\xBF" "a.exe\n", 1, "a.exe\n");
    expectLoaded("S10: Windows line endings work", file, "a.exe\r\n\r\nb.exe\r\n", 2, "a.exe\nb.exe\n");
    expectLoaded("E6: the last line needs no line ending", file, "a.exe\nb.exe", 2, "a.exe\nb.exe\n");
    // The program reads 4096 bytes at a time.
    expectLoaded("S5: a file larger than one read loads completely", file, "a.exe\n#" + std::string(10000, 'x') + "\nb.exe\n", 2,
                 "a.exe\nb.exe\n");
    expectLoaded("E9: spaces and accented letters inside a name work", file, "Pok\xC3\xA9mon Game.exe\n", 1,
                 "Pok\xC3\xA9mon Game.exe\n");
}

void testStops(const fs::path& file)
{
    fs::remove(file);
    expectStop("S11: missing file", file, "is missing");
    writeUnreadable(file);
    expectStop("S12: access denied", file, "access to it is denied");
    fs::remove(file);

    write(file, "a.exe\n# caf\xE9\n");
    expectStop("S12: ANSI text, even in a comment", file, "UTF-8");
    write(file, std::string_view("\xFF\xFE" "a\0.\0e\0x\0e\0", 12));
    expectStop("S12: UTF-16 text", file, "UTF-8");

    write(file, "a.exe\n");
    const HANDLE lock = CreateFileW(file.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (lock == INVALID_HANDLE_VALUE)
        throw std::runtime_error("couldn't lock the test file");
    expectStop("S12: locked by another program", file, "locked");
    CloseHandle(lock);

    expectStop("S12: a folder instead of a file", file.parent_path(), "folder");

    write(file, "");
    expectStop("S13: empty file", file, "no usable names");
    write(file, "\xEF\xBB\xBF" "# note\n\n");
    expectStop("S13: only comments and blank lines", file, "no usable names");
    write(file, "bad\n");
    expectStop("S13: every entry is bad", file, "no usable names",
               "Warning: Line 1 skipped: \"bad\": it doesn't end in .exe.\n");
}

} // namespace

int main()
{
    // The process ID keeps two test runs at the same time apart. The letters \u00E9 and \u65E5 check
    // that paths with non-English characters work (E7).
    const fs::path folder = fs::temp_directory_path() / std::format(L"game-list-tests-\u00E9\u65E5-{}", GetCurrentProcessId());
    try
    {
        fs::create_directories(folder);
        const fs::path file = folder / "games.txt";
        testLines(file);
        testEncodings(file);
        testStops(file);
    }
    catch (const std::exception& error)
    {
        std::cout << "FAIL  the tests couldn't finish: " << error.what() << '\n';
        ++failed;
    }

    std::error_code ignored;
    fs::remove_all(folder, ignored);

    std::cout << passed << " passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
