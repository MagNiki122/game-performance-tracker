#include "game_list.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <climits>
#include <cstddef>
#include <format>
#include <string_view>
#include <system_error>

namespace
{

// Closes a file handle when it goes out of scope, on every path out of a function.
class FileHandle
{
public:
    explicit FileHandle(HANDLE handle) : handle_(handle) {}
    ~FileHandle()
    {
        if (isOpen())
            CloseHandle(handle_);
    }
    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;

    bool isOpen() const { return handle_ != INVALID_HANDLE_VALUE; }
    HANDLE get() const { return handle_; }

private:
    HANDLE handle_;
};

// The text must be shorter than INT_MAX bytes. Bytes that aren't valid UTF-8, such as half of
// a character that was cut in two, become the replacement character U+FFFD.
std::wstring toWide(std::string_view text)
{
    if (text.empty())
        return {};
    const int bytes = static_cast<int>(text.size());
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), bytes, nullptr, 0);
    std::wstring wide(length, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), bytes, wide.data(), length);
    return wide;
}

std::string toUtf8(const std::wstring& wide)
{
    if (wide.empty())
        return {};
    const int length = static_cast<int>(wide.size());
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, nullptr, 0, nullptr, nullptr);
    std::string text(bytes, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, text.data(), bytes, nullptr, nullptr);
    return text;
}

bool isValidUtf8(std::string_view text)
{
    return text.empty()
        || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0) > 0;
}

// Compares names the way Windows compares file names, so É and é match too.
bool sameIgnoringCase(std::string_view a, std::string_view b)
{
    const std::wstring wideA = toWide(a);
    const std::wstring wideB = toWide(b);
    return CompareStringOrdinal(wideA.data(), static_cast<int>(wideA.size()),
                                wideB.data(), static_cast<int>(wideB.size()), TRUE) == CSTR_EQUAL;
}

std::string describeWindowsError(DWORD code)
{
    switch (code)
    {
    case ERROR_ACCESS_DENIED:
        return "access to it is denied";
    case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION:
        return "another program has locked it";
    default:
        return std::format("it can't be read (Windows error {})", code);
    }
}

std::string_view trim(std::string_view text)
{
    const std::size_t first = text.find_first_not_of(" \t");
    if (first == std::string_view::npos)
        return {};
    return text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

// How many bytes the control character at this position takes, or 0 if it isn't one.
// U+0080 to U+009F are control characters too; UTF-8 stores them as C2 80 to C2 9F.
std::size_t controlCharacterLength(std::string_view text, std::size_t position)
{
    const auto byteAt = [&](std::size_t i) { return static_cast<unsigned char>(text[i]); };
    const unsigned char byte = byteAt(position);
    if (byte < 0x20 || byte == 0x7F)
        return 1;
    if (byte == 0xC2 && position + 1 < text.size() && byteAt(position + 1) >= 0x80 && byteAt(position + 1) <= 0x9F)
        return 2;
    return 0;
}

// Shows control characters as codes such as \x1B, because printing them could garble the terminal.
std::string printable(std::string_view text)
{
    std::string result;
    std::size_t position = 0;
    while (position < text.size())
    {
        const std::size_t controlLength = controlCharacterLength(text, position);
        if (controlLength == 0)
        {
            result += text[position];
            ++position;
        }
        else
        {
            for (const char byte : text.substr(position, controlLength))
                result += std::format("\\x{:02X}", static_cast<unsigned char>(byte));
            position += controlLength;
        }
    }
    return result;
}

// Why a line can't be used as a game name. Empty if it can.
std::string problemWith(std::string_view name)
{
    constexpr std::string_view notAllowed = "\\/:*?\"<>|";
    if (const std::size_t found = name.find_first_of(notAllowed); found != std::string_view::npos)
        return std::format("a file name can't contain {}", name[found]);

    for (std::size_t i = 0; i < name.size(); ++i)
    {
        if (controlCharacterLength(name, i) > 0)
            return "it contains a control character";
    }

    constexpr std::string_view ending = ".exe";
    if (name.size() < ending.size() || !sameIgnoringCase(name.substr(name.size() - ending.size()), ending))
        return "it doesn't end in .exe";

    return {};
}

void addLine(GameList& list, std::string_view line, std::size_t lineNumber)
{
    const std::string_view name = trim(line);
    if (name.empty() || name.front() == '#')
        return;

    if (const std::string problem = problemWith(name); !problem.empty())
    {
        list.warnings.push_back(std::format("Line {} skipped: \"{}\": {}.", lineNumber, printable(name), problem));
        return;
    }

    const bool isDuplicate = std::any_of(list.names.begin(), list.names.end(),
                                         [&](const std::string& known) { return sameIgnoringCase(known, name); });
    if (!isDuplicate)
        list.names.emplace_back(name);
}

void addLines(GameList& list, std::string_view text)
{
    for (std::size_t lineNumber = 1; !text.empty(); ++lineNumber)
    {
        const std::size_t end = text.find('\n');
        std::string_view line = text.substr(0, end);
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);

        if (line.ends_with('\r'))
            line.remove_suffix(1);
        addLine(list, line, lineNumber);
    }
}

// Reads the whole file into text. Returns 0, or the Windows error code if it fails.
DWORD readFile(const std::filesystem::path& file, std::string& text)
{
    // Sharing everything means a program that only has the file open, such as an editor, doesn't block us.
    const FileHandle handle(CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (!handle.isOpen())
        return GetLastError();

    char buffer[4096];
    DWORD bytesRead = 0;
    do
    {
        if (!ReadFile(handle.get(), buffer, sizeof(buffer), &bytesRead, nullptr))
            return GetLastError();
        text.append(buffer, bytesRead);
    } while (bytesRead > 0);
    return ERROR_SUCCESS;
}

GameList unusable(const std::string& reason)
{
    GameList list;
    list.error = reason;
    return list;
}

} // namespace

GameList loadGameList(const std::filesystem::path& file)
{
    const std::string shownPath = toUtf8(file.wstring());
    const auto invalid = [&](const std::string& reason) {
        return unusable(std::format("The game list can't be used because {}: {}", reason, shownPath));
    };

    // Windows reports opening a folder as "access denied", which would be a misleading message.
    std::error_code ignored;
    if (std::filesystem::is_directory(file, ignored))
        return invalid("it is a folder, not a file");

    std::string text;
    const DWORD error = readFile(file, text);
    if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
        return unusable(std::format("The game list is missing. The program looked for it here: {}", shownPath));
    if (error != ERROR_SUCCESS)
        return invalid(describeWindowsError(error));

    if (text.size() >= INT_MAX)
        return invalid("it is too large");
    if (!isValidUtf8(text))
        return invalid("it isn't saved as UTF-8 text");

    std::string_view content = text;
    constexpr std::string_view byteOrderMark = "\xEF\xBB\xBF";
    if (content.starts_with(byteOrderMark))
        content.remove_prefix(byteOrderMark.size());

    GameList list;
    addLines(list, content);
    if (list.names.empty())
        list.error = std::format("The game list has no usable names: {}", shownPath);
    return list;
}
