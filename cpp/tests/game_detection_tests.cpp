// Automated tests for game detection. IDs such as S3 are rules in docs/specs/game-detection.md.
// The stand-in games are copies of this test program with other names. They are not real games.

#include "game_detection.h"
#include "test_helpers.h"
#include "tracker.h"
#include "windows_handle.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <chrono>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <optional>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace
{

using Clock = std::chrono::steady_clock;

// Runs a copy of this test program under another name, and ends it when it goes out of scope.
class StandIn
{
public:
    StandIn(const fs::path& folder, const std::string& name)
    {
        wchar_t self[MAX_PATH];
        const DWORD length = GetModuleFileNameW(nullptr, self, MAX_PATH);
        if (length == 0 || length == MAX_PATH)
            throw std::runtime_error("couldn't find the test program");

        const fs::path copy = folder / name;
        fs::copy_file(self, copy, fs::copy_options::skip_existing);

        std::wstring command = L"\"" + copy.wstring() + L"\" --stand-in";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        if (!CreateProcessW(copy.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process_))
            throw std::runtime_error("couldn't start a stand-in game");
    }
    ~StandIn()
    {
        TerminateProcess(process_.hProcess, 0);
        WaitForSingleObject(process_.hProcess, 5000); // So that its file can be deleted.
        CloseHandle(process_.hThread);
        CloseHandle(process_.hProcess);
    }
    StandIn(const StandIn&) = delete;
    StandIn& operator=(const StandIn&) = delete;

private:
    PROCESS_INFORMATION process_{};
};

// The real list of programs, but it gives up after 4 checks so that a failing test can't wait forever.
std::function<ProgramNames()> realProgramsWithLimit()
{
    return [checks = 0]() mutable {
        if (++checks > 4)
            throw std::runtime_error("the stand-in game was never found");
        return listRunningPrograms();
    };
}

// Fakes what is running: each check gets the next entry, and nullopt means Windows failed.
std::function<ProgramNames()> fakePrograms(std::vector<ProgramNames> checks)
{
    return [checks, next = std::size_t{0}]() mutable {
        if (next == checks.size())
            throw std::runtime_error("the game wasn't found in any of the checks");
        return checks[next++];
    };
}

void expectFound(const std::string& name, const std::vector<std::string>& games, const std::vector<ProgramNames>& checks,
                 const std::string& expected, int expectedWarnings = 0)
{
    std::ostringstream err;
    std::string game;
    try
    {
        game = waitForGame(games, fakePrograms(checks), 1ms, err);
    }
    catch (const std::exception& error)
    {
        check(name, false, {-1, "", err.str() + error.what()});
        return;
    }

    int warnings = 0;
    const std::string text = err.str();
    for (std::size_t at = text.find("Warning: "); at != std::string::npos; at = text.find("Warning: ", at + 1))
        ++warnings;
    check(name, game == expected && warnings == expectedWarnings, {0, game, text});
}

void testChoosing()
{
    using Names = std::vector<std::string>;
    expectFound("S5: the game highest in the list wins", {"a.exe", "b.exe"}, {Names{"b.exe", "a.exe"}}, "a.exe");
    expectFound("S6: upper and lower case don't matter, and Windows' version is shown", {"game.exe"}, {Names{"GAME.exe"}}, "GAME.exe");
    expectFound("S6: only the whole name matches", {"game.exe"}, {Names{"mygame.exe", "game.exe.exe", "game"}, Names{"game.exe"}},
                "game.exe");
    expectFound("E2: several copies are reported once", {"a.exe"}, {Names{"a.exe", "a.exe"}}, "a.exe");
    expectFound("E3: it keeps waiting until a check finds a game", {"a.exe"}, {Names{}, Names{"other.exe"}, Names{"a.exe"}}, "a.exe");
    expectFound("E4: an empty name is skipped", {"a.exe"}, {Names{"", "a.exe"}}, "a.exe");
    expectFound("E5: Windows failing is reported once, and it keeps trying", {"a.exe"},
                {std::nullopt, std::nullopt, Names{}, std::nullopt, Names{"a.exe"}}, "a.exe", 1);
}

// Remembers what had been written at the last flush. Text that isn't flushed could stay
// invisible to the user during the wait.
class FlushRecorder : public std::stringbuf
{
public:
    std::string flushed;

protected:
    int sync() override
    {
        flushed = str();
        return 0;
    }
};

void testWaiting(const fs::path& folder)
{
    const fs::path file = folder / "waiting-games.txt";
    std::ofstream(file) << "a.exe\n";

    FlushRecorder recorder;
    std::ostream out(&recorder);
    std::ostringstream err;
    std::string shownBeforeWaiting;
    std::vector<Clock::time_point> checks;
    const auto listPrograms = [&] {
        checks.push_back(Clock::now());
        if (checks.size() > 2)
            throw std::runtime_error("the game wasn't found at the second check");
        if (checks.size() == 2)
            return ProgramNames(std::vector<std::string>{"a.exe"});
        shownBeforeWaiting = recorder.flushed;
        return ProgramNames(std::vector<std::string>{});
    };

    std::string problem;
    try
    {
        runTracker(file, out, err, listPrograms);
    }
    catch (const std::exception& error)
    {
        problem = error.what();
    }

    check("S1: the waiting line is shown before the wait",
          shownBeforeWaiting == "Game Performance Tracker\nGames in list: 1\na.exe\nWaiting For Game...\n",
          {0, shownBeforeWaiting, problem});

    const auto gap = checks.size() >= 2 ? std::chrono::duration_cast<std::chrono::milliseconds>(checks[1] - checks[0]) : 0ms;
    check("Q4: it checks every 3 seconds", gap >= 2900ms && gap <= 3500ms,
          {0, std::format("{} ms between checks", gap.count()), problem});
}

void testRealPrograms(const fs::path& folder)
{
    // The process ID makes these names unique, so nothing else on the PC can match.
    const std::string first = std::format("stand-in-first-{}.exe", GetCurrentProcessId());
    const std::string second = std::format("stand-in-second-{}.exe", GetCurrentProcessId());
    const fs::path file = folder / "detection-games.txt";
    std::ofstream(file) << first << "\nbad line\n" << second << '\n';

    const std::string beforeWaiting = std::format("Game Performance Tracker\nGames in list: 2\n{}\n{}\nWaiting For Game...\n", first, second);
    const auto run = [&](const std::string& name, const std::string& expected, Clock::time_point& finished) {
        std::ostringstream out;
        std::ostringstream err;
        int exitCode = -1; // Never a real exit code, so the test fails if the tracker doesn't finish.
        try
        {
            exitCode = runTracker(file, out, err, realProgramsWithLimit());
        }
        catch (const std::exception& error)
        {
            err << error.what();
        }
        finished = Clock::now();
        const bool ok = exitCode == 0 && out.str() == beforeWaiting + "Game Detected: " + expected + "\n"
            && err.str() == "Warning: Line 2 skipped: \"bad line\": it doesn't end in .exe.\n";
        check(name, ok, {exitCode, out.str(), err.str()});
    };

    Clock::time_point finished;
    {
        const StandIn lower(folder, second);
        const StandIn higher(folder, first);
        const Clock::time_point started = Clock::now();
        run("S1, S2, S5, S8: running games are found after a warning, highest in the list first", first, finished);
        check("S4: a game that is already running is reported within 4 seconds", finished - started < 4s, {});
    }
    {
        std::optional<StandIn> game;
        Clock::time_point started;
        std::string startProblem;
        std::jthread starter([&] {
            std::this_thread::sleep_for(500ms); // Just after the first check, so it has to wait for the next one.
            started = Clock::now();
            try
            {
                game.emplace(folder, second);
            }
            catch (const std::exception& error)
            {
                startProblem = error.what(); // An exception that leaves a thread would end the whole program.
            }
        });
        run("S1, S2: a game that starts during the wait is found", second, finished);
        starter.join();
        check("S3: a game that starts during the wait is reported within 4 seconds",
              startProblem.empty() && finished - started < 4s, {0, "", startProblem});
    }
}

} // namespace

void runGameDetectionTests(const fs::path& folder)
{
    testChoosing();
    testWaiting(folder);
    testRealPrograms(folder);
}
