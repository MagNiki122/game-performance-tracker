// Automated tests for finding games and noticing that they closed. IDs such as F3 S5 are rules in
// docs/specs/game-detection.md (F3) and docs/specs/game-close-detection.md (F4).
// The stand-in games are copies of this test program with other names. They are not real games.

#include "game_detection.h"
#include "platform.h"
#include "simulated_pc.h"
#include "test_helpers.h"
#include "tracker.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <optional>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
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

using Names = std::vector<std::string>;

const std::string waiting = "Waiting For Game...\n";
const std::string closed = "Application Closed\n" + waiting;

std::string detected(const std::string& game)
{
    return "Game Detected: " + game + "\n";
}

// Whether this is a complete CPU line, such as "21:15:03  CPU 23.4%". '0' in the pattern means any digit.
bool isCpuLine(const std::string& line)
{
    const auto matches = [](std::string text, const std::string& pattern) {
        for (char& character : text)
        {
            if (character >= '0' && character <= '9')
                character = '0';
        }
        return text == pattern;
    };
    const std::string start = "00:00:00  CPU ";
    return matches(line, start + "0.0%") || matches(line, start + "00.0%") || matches(line, start + "000.0%")
        || matches(line, start + "not available");
}

// Removes the CPU lines (F5), so that a test can check the other messages.
std::string withoutCpuLines(const std::string& text)
{
    std::istringstream lines(text);
    std::string result;
    for (std::string line; std::getline(lines, line);)
    {
        if (!isCpuLine(line))
            result += line + '\n';
    }
    return result;
}

// Fakes what is running: each check gets the next entry, and nullopt means Windows failed.
// The checks are 1 ms apart on a simulated clock, so no CPU sample is ever due.
// The expected output leaves out the first waiting line, which is always there.
void expectOutput(const std::string& name, const std::vector<std::string>& games, const std::vector<ProgramNames>& checks,
                  const std::string& expected, int expectedWarnings = 0)
{
    std::size_t next = 0;
    SimulatedPc pc;
    Platform platform = pc.platform();
    platform.listPrograms = [&] {
        if (next == checks.size())
            throw EndOfTest();
        return checks[next++];
    };

    std::ostringstream out;
    std::ostringstream err;
    try
    {
        watchGames(games, platform, 1ms, out, err);
    }
    catch (const EndOfTest&)
    {
    }

    int warnings = 0;
    const std::string text = err.str();
    for (std::size_t at = text.find("Warning: "); at != std::string::npos; at = text.find("Warning: ", at + 1))
        ++warnings;
    check(name, out.str() == waiting + expected && warnings == expectedWarnings, {stillRunning, out.str(), text});
}

void testFinding()
{
    expectOutput("F3 S5: the game highest in the list wins", {"a.exe", "b.exe"}, {Names{"b.exe", "a.exe"}}, detected("a.exe"));
    expectOutput("F3 S6: upper and lower case don't matter, and Windows' version is shown", {"game.exe"}, {Names{"GAME.exe"}},
                 detected("GAME.exe"));
    expectOutput("F3 S6: only the whole name matches", {"game.exe"}, {Names{"mygame.exe", "game.exe.exe", "game"}}, "");
    expectOutput("F3 E2: several copies are reported once", {"a.exe"}, {Names{"a.exe", "a.exe"}}, detected("a.exe"));
    expectOutput("F3 E3: it keeps waiting until a check finds a game", {"a.exe"}, {Names{}, Names{"other.exe"}, Names{"a.exe"}},
                 detected("a.exe"));
    expectOutput("F3 E4: an empty name is skipped", {"a.exe"}, {Names{"", "a.exe"}}, detected("a.exe"));
    expectOutput("F3 E5: Windows failing is reported once, and it keeps trying", {"a.exe"},
                 {std::nullopt, std::nullopt, Names{}, std::nullopt, Names{"a.exe"}}, detected("a.exe"), 1);
}

void testClosing()
{
    const std::vector<std::string> games{"high.exe", "low.exe"};
    const Names none;
    const Names high{"high.exe"};
    const Names low{"low.exe"};
    const Names both{"low.exe", "high.exe"};

    expectOutput("F4 S1: a running game is reported only once", games, {high, high, high}, detected("high.exe"));
    expectOutput("F4 S2: it reports that the game closed and waits again", games, {high, none, none}, detected("high.exe") + closed);
    expectOutput("F4 S3, S4: a restart and another game are new sessions", games, {high, none, high, none, low, none},
                 detected("high.exe") + closed + detected("high.exe") + closed + detected("low.exe") + closed);
    expectOutput("F4 S5: it switches to a game higher in the list", games, {low, both, both, high},
                 detected("low.exe") + detected("high.exe"));
    expectOutput("F4 S6: it ignores a game lower in the list", games, {high, both, high}, detected("high.exe"));
    expectOutput("F4 E1: the game has closed only when its last copy closes", games,
                 {Names{"HIGH.exe", "high.exe"}, high, none}, detected("HIGH.exe") + closed);
    expectOutput("F4 E2: a lower game left open is tracked after the higher one closes", games, {both, low},
                 detected("high.exe") + closed + detected("low.exe"));
    expectOutput("F4 E3: a close and a higher game in one check is a new session", games, {low, high},
                 detected("low.exe") + closed + detected("high.exe"));
    expectOutput("F4 E4: a restart between two checks can't be seen", games, {high, high}, detected("high.exe"));
    expectOutput("F4 E5: Windows failing doesn't count as closing", games, {high, std::nullopt, high, std::nullopt, none},
                 detected("high.exe") + closed, 1);
    expectOutput("F4 E5: the message appears once for waiting and tracking together", games, {std::nullopt, high, std::nullopt},
                 detected("high.exe"), 1);
}

// Remembers what had been written at the last flush, and when, leaving out CPU lines. Text that
// isn't flushed could stay invisible to the user until later.
class FlushRecorder : public std::stringbuf
{
public:
    std::string flushed;
    Clock::time_point time;

protected:
    int sync() override
    {
        if (const std::string text = withoutCpuLines(str()); flushed != text)
        {
            flushed = text;
            time = Clock::now();
        }
        return 0;
    }
};

// Runs the whole tracker with the real list of running programs, while stand-in games start and
// close. Each change is made just after a check, which is the longest it can take to be noticed.
void testStandIns(const fs::path& folder)
{
    // The process ID makes these names unique, so nothing else on the PC can match.
    const std::string high = std::format("stand-in-high-{}.exe", GetCurrentProcessId());
    const std::string low = std::format("stand-in-low-{}.exe", GetCurrentProcessId());
    const fs::path file = folder / "stand-in-games.txt";
    std::ofstream(file) << high << "\nbad line\n" << low << '\n';

    std::optional<StandIn> highGame;
    std::optional<StandIn> lowGame;
    struct Step
    {
        std::string name;
        std::function<void()> change; // What happens just after the check before this step.
        std::string expected;         // What the tracker then has to print.
    };
    const std::vector<Step> steps{
        {"F3 S3: a game that starts is found", [&] { lowGame.emplace(folder, low); }, detected(low)},
        {"F4 S5: it switches to a higher game that starts", [&] { highGame.emplace(folder, high); }, detected(high)},
        {"F4 S2, E2: it notices the close and tracks the lower game", [&] { highGame.reset(); }, closed + detected(low)},
        {"F4 S2: it notices that the last game closed", [&] { lowGame.reset(); }, closed},
    };

    FlushRecorder recorder;
    std::ostream out(&recorder);
    std::ostringstream err;
    const std::string start = std::format("Game Performance Tracker\nGames in list: 2\n{}\n{}\n", high, low) + waiting;
    std::string shown = start;
    std::size_t checks = 0;
    std::vector<Clock::time_point> changed; // When each step's change was made.
    Clock::time_point previousCheckEnded;

    Platform platform;
    platform.listPrograms = [&] {
        if (checks == 0)
        {
            check("F3 S1, S8: after a warning, the waiting line is shown before the first check",
                  recorder.flushed == start && err.str() == "Warning: Line 2 skipped: \"bad line\": it doesn't end in .exe.\n",
                  {stillRunning, recorder.flushed, err.str()});
        }
        else
        {
            const auto pause = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - previousCheckEnded);
            check(std::format("F4 S1: pause {} between checks is 3 seconds", checks), pause >= 2900ms && pause <= 3500ms,
                  {stillRunning, std::format("{} ms", pause.count()), ""});
        }
        if (checks >= 2) // The change before the previous check has been reported by now.
        {
            const Step& step = steps[checks - 2];
            shown += step.expected;
            check(step.name + ", within 4 seconds", recorder.flushed == shown && recorder.time - changed[checks - 2] < 4s,
                  {stillRunning, recorder.flushed, err.str()});
        }
        if (checks > steps.size())
            throw EndOfTest();

        const ProgramNames programs = listRunningPrograms();
        if (checks < steps.size())
        {
            changed.push_back(Clock::now());
            steps[checks].change();
        }
        ++checks;
        previousCheckEnded = Clock::now();
        return programs;
    };

    bool allStepsRan = false;
    int exitCode = stillRunning;
    try
    {
        exitCode = runTracker(file, out, err, platform);
    }
    catch (const EndOfTest&)
    {
        allStepsRan = true;
    }
    // Without this, a tracker that stopped early would skip the checks above without a FAIL.
    check("F4 S1: the tracker keeps running through every step", allStepsRan,
          {exitCode, recorder.str(), err.str()});

    // A game is tracked for about 9 seconds, in three sessions of about 3 seconds each.
    const std::string all = recorder.str();
    const auto lineCount = [](const std::string& text) { return std::count(text.begin(), text.end(), '\n'); };
    const auto cpuLines = lineCount(all) - lineCount(withoutCpuLines(all));
    check("F5 S1: CPU lines appear while a stand-in game is tracked", cpuLines >= 6 && cpuLines <= 9, {exitCode, all, err.str()});
}

void testAlreadyRunning(const fs::path& folder)
{
    const std::string high = std::format("stand-in-high-{}.exe", GetCurrentProcessId());
    const std::string low = std::format("stand-in-low-{}.exe", GetCurrentProcessId());
    const StandIn lowGame(folder, low);
    const StandIn highGame(folder, high);

    bool checked = false;
    Platform platform;
    platform.listPrograms = [&] {
        if (checked)
            throw EndOfTest();
        checked = true;
        return listRunningPrograms();
    };
    std::ostringstream out;
    std::ostringstream err;
    try
    {
        watchGames({high, low}, platform, 1ms, out, err);
    }
    catch (const EndOfTest&)
    {
    }
    check("F3 S4, S5: of the games already running, the highest is found at the first check", out.str() == waiting + detected(high),
          {stillRunning, out.str(), err.str()});
}

} // namespace

void runGameDetectionTests(const fs::path& folder)
{
    testFinding();
    testClosing();
    testAlreadyRunning(folder);
    testStandIns(folder);
}
