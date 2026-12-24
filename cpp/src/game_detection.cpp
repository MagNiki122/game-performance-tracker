#include "game_detection.h"

#include "clocks.h"
#include "platform.h"
#include "session.h"
#include "text.h"
#include "windows_handle.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <tlhelp32.h>

#include <algorithm>
#include <chrono>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace
{

// Returns the program's name as Windows reports it, or nothing if it isn't running.
std::optional<std::string> findProgram(const std::string& name, const std::vector<std::string>& programs)
{
    for (const std::string& program : programs)
    {
        if (sameIgnoringCase(name, program))
            return program;
    }
    return std::nullopt;
}

// Returns the running game that is highest in the list, or nothing if none is running.
std::optional<std::string> findHighestGame(const std::vector<std::string>& games, const std::vector<std::string>& programs)
{
    for (const std::string& game : games)
    {
        if (const std::optional<std::string> found = findProgram(game, programs))
            return found;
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

void watchGames(const std::vector<std::string>& games, const Platform& platform, std::chrono::milliseconds pause,
                std::ostream& out, std::ostream& err)
{
    // Everything is flushed so that it appears at once, even when it goes to a file.
    out << "Waiting For Game...\n" << std::flush;

    std::optional<std::string> tracked; // The game that was found, or nothing while waiting.
    std::optional<Session> session;     // The tracked game's samples. Exists only while a game is tracked.
    bool warned = false;

    const auto checkGames = [&] {
        const ProgramNames programs = platform.listPrograms();
        if (programs)
        {
            if (tracked && !findProgram(*tracked, *programs))
            {
                out << "Application Closed\nWaiting For Game...\n" << std::flush;
                tracked.reset();
                session.reset();
            }

            // If the tracked game is still running, a different result here can only be a game higher in the list.
            const std::optional<std::string> highest = findHighestGame(games, *programs);
            if (highest && (!tracked || !sameIgnoringCase(*highest, *tracked)))
            {
                out << "Game Detected: " << *highest << '\n' << std::flush;
                tracked = highest;
                session.emplace(platform); // After printing, so that no reading covers the time before it.
            }
        }
        else if (!warned)
        {
            // Not knowing what is running doesn't mean the game has closed, so tracked stays as it is.
            err << "Warning: Windows couldn't provide the list of running programs. The tracker will keep trying.\n" << std::flush;
            warned = true;
        }
    };

    std::chrono::steady_clock::time_point nextCheck = platform.readClocks().steady;
    for (;;)
    {
        // The sample goes first if both are due, because a check can be slow.
        if (session)
            session->update(out);

        if (platform.readClocks().steady >= nextCheck)
        {
            checkGames();
            nextCheck = platform.readClocks().steady + pause;
        }

        const auto next = session ? std::min(nextCheck, session->nextDue()) : nextCheck;
        const auto now = platform.readClocks().steady;
        if (next > now)
            platform.wait(next - now);
    }
}
