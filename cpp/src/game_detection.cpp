#include "game_detection.h"

#include "text.h"
#include "windows_handle.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <tlhelp32.h>

#include <chrono>
#include <functional>
#include <optional>
#include <ostream>
#include <string>
#include <thread>
#include <vector>

namespace
{

std::optional<std::string> findGame(const std::vector<std::string>& games, const std::vector<std::string>& programs)
{
    // The games are the outer loop, so a game higher in the list always wins.
    for (const std::string& game : games)
    {
        for (const std::string& program : programs)
        {
            if (sameIgnoringCase(game, program))
                return program;
        }
    }
    return std::nullopt;
}

} // namespace

ProgramNames listRunningPrograms()
{
    // This handle is to a snapshot, a copy of Windows' list, not to any program in it.
    const WindowsHandle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snapshot.isOpen())
        return std::nullopt;

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry); // Windows checks this to know which version of the structure we use.

    std::vector<std::string> names;
    BOOL found = Process32FirstW(snapshot.get(), &entry);
    while (found)
    {
        names.push_back(toUtf8(entry.szExeFile));
        found = Process32NextW(snapshot.get(), &entry);
    }

    // Both functions also return false at the end of the list, which isn't a failure.
    if (GetLastError() != ERROR_NO_MORE_FILES)
        return std::nullopt;
    return names;
}

std::string waitForGame(const std::vector<std::string>& games, const std::function<ProgramNames()>& listPrograms,
                        std::chrono::milliseconds pause, std::ostream& err)
{
    bool warned = false;
    for (;;)
    {
        const ProgramNames programs = listPrograms();
        if (programs)
        {
            if (const std::optional<std::string> game = findGame(games, *programs))
                return *game;
        }
        else if (!warned)
        {
            err << "Warning: Windows couldn't provide the list of running programs. The tracker will keep trying.\n" << std::flush;
            warned = true;
        }
        std::this_thread::sleep_for(pause);
    }
}
