#include "tracker.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <filesystem>
#include <iostream>
#include <ostream>
#include <string>

namespace
{

// Makes the terminal show our UTF-8 text correctly, then restores its setting,
// because the setting belongs to the terminal and would outlive this program.
class Utf8Console
{
public:
    Utf8Console() : previous_(GetConsoleOutputCP()) { SetConsoleOutputCP(CP_UTF8); }
    ~Utf8Console()
    {
        if (previous_ != 0) // 0 means there is no terminal.
            SetConsoleOutputCP(previous_);
    }
    Utf8Console(const Utf8Console&) = delete;
    Utf8Console& operator=(const Utf8Console&) = delete;

private:
    UINT previous_;
};

// The folder this .exe is in, whichever folder it was started from. Empty if Windows can't say.
std::filesystem::path programFolder()
{
    std::wstring path(MAX_PATH, L'\0');
    for (;;)
    {
        const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length == 0)
            return {};
        if (length < path.size())
        {
            path.resize(length);
            return std::filesystem::path(path).parent_path();
        }
        path.resize(path.size() * 2); // The path was cut off, so try again with more room.
    }
}

} // namespace

int main()
{
    const Utf8Console console;

    const std::filesystem::path folder = programFolder();
    if (folder.empty())
    {
        std::cout << titleLine << std::flush;
        std::cerr << "Error: Windows didn't say which folder the program is in, so the game list can't be found.\n";
        return 1;
    }
    return runTracker(folder / "games.txt", std::cout, std::cerr);
}
