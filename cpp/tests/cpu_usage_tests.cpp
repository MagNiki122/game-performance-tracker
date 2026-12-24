// Automated tests for sampling CPU usage. IDs such as S5 are rules in docs/specs/cpu-usage.md (F5).
// Except where a name says otherwise, the clocks, readings and games are simulated.

#include "clocks.h"
#include "cpu_usage.h"
#include "game_detection.h"
#include "platform.h"
#include "session.h"
#include "simulated_pc.h"
#include "test_helpers.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <chrono>
#include <cstddef>
#include <format>
#include <initializer_list>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace
{

using namespace std::chrono_literals;
using Names = std::vector<std::string>;
using Time = SimulatedPc::Time;

const std::string waiting = "Waiting For Game...\n";
const std::string detected = "Game Detected: game.exe\n";
const std::string missing = "not available";

// The line for a sample that was due at this time.
std::string line(const SimulatedPc& pc, Time due, const std::string& usage)
{
    return localTimeText(pc.wallAt(due)) + "  CPU " + usage + "\n";
}

// Runs the tracker's loop on a simulated PC until the test's end time, and returns its output.
Result run(SimulatedPc& pc, const Names& games = {"game.exe"})
{
    std::ostringstream out;
    std::ostringstream err;
    try
    {
        watchGames(games, pc.platform(), 3s, out, err);
    }
    catch (const EndOfTest&)
    {
    }
    return {stillRunning, out.str(), err.str()};
}

void expectOutput(const std::string& name, SimulatedPc& pc, const std::string& expected)
{
    const Result result = run(pc);
    check(name, result.out == waiting + expected, result);
}

std::string describe(const std::vector<Time>& times)
{
    std::string text;
    for (const Time time : times)
        text += std::format("{} ", std::chrono::duration_cast<std::chrono::milliseconds>(time));
    return text;
}

// Remembers what had been written at the last flush.
class FlushedText : public std::stringbuf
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

void testFlushing()
{
    SimulatedPc pc;
    pc.programs = Names{"game.exe"};
    pc.endAt(2500ms);

    FlushedText buffer;
    std::ostream out(&buffer);
    std::ostringstream err;
    bool alwaysFlushed = true;
    Platform platform = pc.platform();
    platform.wait = [&](Time time) {
        alwaysFlushed = alwaysFlushed && buffer.flushed == buffer.str();
        pc.advance(time);
    };
    try
    {
        watchGames({"game.exe"}, platform, 3s, out, err);
    }
    catch (const EndOfTest&)
    {
    }
    const std::string expected = waiting + detected + line(pc, 1s, "0.0%") + line(pc, 2s, "0.0%");
    check("S1: each line appears at once, before the tracker waits again", alwaysFlushed && buffer.str() == expected,
          {stillRunning, buffer.flushed, err.str()});
}

void testUsage()
{
    const auto usage = [](CpuTimes earlier, CpuTimes later) { return cpuUsage(earlier, later); };
    check("S1: usage is the busy share of the time between two readings", usage({100, 200}, {175, 300}) == 25.0, {});
    check("S6: fully idle is 0%", usage({100, 200}, {200, 300}) == 0.0, {});
    check("S1: fully busy is 100%", usage({100, 200}, {100, 300}) == 100.0, {});
    check("S6: slightly more idle than total time is 0%", usage({100, 200}, {201, 300}) == 0.0, {});
    check("E1: times that didn't move give no usage", !usage({100, 200}, {100, 200}), {});
    check("E1: times that went backwards give no usage", !usage({100, 200}, {90, 300}) && !usage({100, 200}, {100, 190}), {});
}

void testLines()
{
    {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.load = 0.234;
        pc.endAt(2500ms);
        expectOutput("S1: each sample prints one line", pc, detected + line(pc, 1s, "23.4%") + line(pc, 2s, "23.4%"));
    }
    {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.endAt(1500ms);
        expectOutput("S6: a 0% reading shows 0.0%", pc, detected + line(pc, 1s, "0.0%"));
    }
    {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.at(1500ms, [&] { pc.changeWallClock(1h); });
        pc.endAt(2500ms);
        expectOutput("S1: the time follows a change to the PC's clock", pc,
                     detected + line(pc, 1s, "0.0%") + line(pc, 1h + 2s, "0.0%"));
    }
    {
        // Sample 1 is due 0.9 seconds into a second, so 100 ms is enough to show the wrong one.
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.at(1500ms, [&] { pc.changeWallClock(150ms); });
        pc.endAt(2500ms);
        expectOutput("S1: a tiny clock correction doesn't look like a skipped sample", pc,
                     detected + line(pc, 1s, "0.0%") + line(pc, 2s, "0.0%"));
    }

    SYSTEMTIME before{};
    SYSTEMTIME after{};
    std::string text;
    do // Try again if the second changed in between.
    {
        GetLocalTime(&before);
        text = localTimeText(std::chrono::system_clock::now());
        GetLocalTime(&after);
    } while (before.wSecond != after.wSecond);
    check("S1: the time shown is the PC's local time (real clock)",
          text == std::format("{:02}:{:02}:{:02}", before.wHour, before.wMinute, before.wSecond), {0, text, ""});
}

void testSchedule()
{
    {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.waitsOverrun = 20ms;
        pc.readTakes = 30ms;
        pc.endAt(60500ms);
        const Result result = run(pc);
        // The session starts at 0, and the first reading is its starting point. If the overruns
        // added up, sample 60 would be over a second late.
        bool onTime = pc.readsStarted.size() == 61;
        for (std::size_t n = 1; onTime && n < pc.readsStarted.size(); ++n)
        {
            const Time lateness = pc.readsStarted[n] - n * 1s;
            onTime = lateness >= 0ms && lateness <= 50ms; // One overrun and one reading.
        }
        check("S2: delays don't add up over 60 samples", onTime, {stillRunning, describe(pc.readsStarted), result.err});
    }

    // The check at 3 seconds ends the given time after sample 4 was due.
    const auto lateSample = [](Time lateness) {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.at(2500ms, [&] { pc.listTakes = 1s + lateness; });
        pc.endAt(5500ms);
        std::string expected = detected;
        for (int n = 1; n <= 5; ++n)
        {
            if (n != 4 || lateness <= 500ms)
                expected += line(pc, n * 1s, "0.0%");
        }
        expectOutput(std::format("S2, S3: a sample {} late is {}", std::chrono::duration_cast<std::chrono::milliseconds>(lateness),
                                 lateness <= 500ms ? "taken" : "skipped"),
                     pc, expected);
    };
    lateSample(499ms);
    lateSample(500ms);
    lateSample(501ms);

    {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.at(2500ms, [&] { pc.listTakes = 3700ms; });
        pc.at(3500ms, [&] { pc.load = 1; });
        pc.at(5500ms, [&] { pc.load = 0; });
        pc.endAt(8500ms);
        // Sample 7 covers 4 seconds, and 2 of them were busy.
        expectOutput("S3, E2: skipped samples aren't made up for, and the next covers the gap", pc,
                     detected + line(pc, 1s, "0.0%") + line(pc, 2s, "0.0%") + line(pc, 3s, "0.0%") + line(pc, 7s, "50.0%")
                         + line(pc, 8s, "0.0%"));
    }
    {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.listTakes = 200ms;
        pc.endAt(20s);
        const Result result = run(pc);
        bool ok = pc.checksEnded.size() == 7; // Checks start at 0, 3.2, 6.4 and so on, up to 19.2 seconds.
        for (std::size_t n = 1; ok && n < pc.checksStarted.size(); ++n)
            ok = pc.checksStarted[n] - pc.checksEnded[n - 1] == 3s;
        check("S10: each check starts 3 seconds after the last one ended", ok,
              {stillRunning, describe(pc.checksStarted), result.err});
    }
}

void testSessions()
{
    {
        SimulatedPc pc;
        pc.load = 1;
        pc.at(5s, [&] { pc.programs = Names{"game.exe"}; });
        pc.at(6s, [&] { pc.load = 0; });
        pc.endAt(7500ms);
        expectOutput("S5: the first reading covers no time before the game was detected", pc, detected + line(pc, 7s, "0.0%"));
    }
    {
        // The check at 3.3 seconds ends at 3.6 and finds the higher game. The CPU is busy until then.
        SimulatedPc pc;
        pc.programs = Names{"low.exe"};
        pc.listTakes = 300ms;
        pc.load = 1;
        pc.at(3s, [&] { pc.programs = Names{"low.exe", "high.exe"}; });
        pc.at(3600ms, [&] { pc.load = 0; });
        pc.endAt(5s);
        const Result result = run(pc, {"high.exe", "low.exe"});
        const std::string expected = waiting + "Game Detected: low.exe\n" + line(pc, 1300ms, "100.0%") + line(pc, 2300ms, "100.0%")
            + line(pc, 3300ms, "100.0%") + "Game Detected: high.exe\n" + line(pc, 4600ms, "0.0%");
        check("S5: after a switch, the first reading covers no time before it", result.out == expected, result);
    }
    {
        SimulatedPc pc;
        pc.at(4s, [&] { pc.programs = Names{"game.exe"}; });
        pc.at(7s, [&] { pc.programs = Names{}; });
        pc.endAt(20s);
        const Result result = run(pc);
        // Found at 6 seconds and gone at 9. Reads: the starting point, then samples 1 to 3.
        const std::string expected = waiting + detected + line(pc, 7s, "0.0%") + line(pc, 8s, "0.0%") + line(pc, 9s, "0.0%")
            + "Application Closed\n" + waiting;
        check("S9: no CPU lines or readings while waiting for a game", result.out == expected && pc.readsStarted.size() == 4, result);
    }
    {
        SimulatedPc pc;
        const Platform platform = pc.platform();
        std::ostringstream out;
        Session session(platform);
        for (int n = 1; n <= 36000; ++n)
        {
            pc.cpuFails = n == 2;
            pc.load = n == 3 ? 0.5 : 0;
            pc.advance(1s);
            session.update(out);
        }
        const std::vector<Sample>& samples = session.samples();
        bool ok = samples.size() == 36000 && sizeof(Sample) <= 32;
        for (std::size_t i = 0; ok && i < samples.size(); ++i)
            ok = samples[i].time == pc.wallAt((i + 1) * 1s);
        // Sample 3 covers 2 seconds, because sample 2 failed, and half of the second one was busy.
        ok = ok && samples[0].cpu == 0.0 && !samples[1].cpu && samples[2].cpu == 25.0 && samples[3].cpu == 0.0;
        check("S8: every sample of 10 hours is kept, with its time and value or missing", ok,
              {0, std::format("{} samples of {} bytes", samples.size(), sizeof(Sample)), ""});
    }
}

void testFailures()
{
    {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.at(1500ms, [&] { pc.cpuFails = true; });
        pc.at(2s, [&] { pc.load = 1; });
        pc.at(3500ms, [&] { pc.cpuFails = false; });
        pc.endAt(5500ms);
        // Sample 4 covers 3 seconds, and 2 of them were busy.
        expectOutput("E1, E2: failed readings are shown each time, and the next covers the gap", pc,
                     detected + line(pc, 1s, "0.0%") + line(pc, 2s, missing) + line(pc, 3s, missing) + line(pc, 4s, "66.7%")
                         + line(pc, 5s, "100.0%"));
    }
    {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.cpuFails = true;
        pc.load = 0.5;
        pc.at(1500ms, [&] { pc.cpuFails = false; });
        pc.endAt(3500ms);
        expectOutput("E3: if the start fails, samples are missing until two measurements have worked", pc,
                     detected + line(pc, 1s, missing) + line(pc, 2s, missing) + line(pc, 3s, "50.0%"));
    }
    {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.at(1s, [&] { pc.programs = std::nullopt; });
        pc.endAt(5500ms);
        const Result result = run(pc);
        std::string expected = waiting + detected;
        for (int n = 1; n <= 5; ++n)
            expected += line(pc, n * 1s, "0.0%");
        check("E5: samples continue when Windows can't provide the running programs",
              result.out == expected && result.err.starts_with("Warning: "), result);
    }
}

void testSleep()
{
    {
        // Asleep from 2.5 to 102.7 seconds. The wait then has 0.5 seconds left, so it ends at 103.2.
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.at(2500ms, [&] { pc.sleepFor(100200ms); });
        pc.endAt(105500ms);
        expectOutput("E4: a sample due on waking is missing, and later ones keep the original schedule", pc,
                     detected + line(pc, 1s, "0.0%") + line(pc, 2s, "0.0%") + line(pc, 103s, missing) + line(pc, 104s, "0.0%")
                         + line(pc, 105s, "0.0%"));
    }
    {
        // Asleep from 2.9 to 103.6 seconds, and the wait ends at 103.7. Sample 103 is too late.
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.at(2900ms, [&] { pc.sleepFor(100700ms); });
        pc.endAt(104500ms);
        expectOutput("E4: if no sample is due on waking, the next has a reading that doesn't cover the sleep", pc,
                     detected + line(pc, 1s, "0.0%") + line(pc, 2s, "0.0%") + line(pc, 104s, "0.0%"));
    }
    for (const bool countersReadFirst : {false, true})
    {
        // Falls asleep while sample 2 is being read, from 2.05 to 102.05 seconds. Windows may have
        // read the counters before or after the sleep, and the tracker can't tell which.
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.countersReadFirst = countersReadFirst;
        pc.at(1500ms, [&] { pc.readTakes = 100ms; });
        pc.at(2050ms, [&] { pc.sleepFor(100s); });
        pc.endAt(104500ms);
        expectOutput(std::format("E4: no reading covers a sleep just {} the counters are read", countersReadFirst ? "after" : "before"), pc,
                     detected + line(pc, 1s, "0.0%") + line(pc, 2s, missing) + line(pc, 102s, missing) + line(pc, 103s, "0.0%")
                         + line(pc, 104s, "0.0%"));
    }
    {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.at(2500ms, [&] {
            pc.sleepFor(100s);
            pc.programs = Names{};
        });
        pc.endAt(104s);
        const Result result = run(pc);
        check("E4: if the game is gone after a sleep, the session ends", result.out.ends_with("Application Closed\n" + waiting), result);
    }
}

void testRealReadings()
{
    const std::optional<CpuTimes> first = readCpuTimes();
    const Clocks before = readClocks();
    std::this_thread::sleep_for(200ms);
    const std::optional<CpuTimes> second = readCpuTimes();
    const Clocks after = readClocks();

    const std::optional<double> usage = first && second ? cpuUsage(*first, *second) : std::nullopt;
    check("S7: Windows provides CPU times that give a usage from 0 to 100% (real reading, accuracy not checked)",
          usage && *usage >= 0 && *usage <= 100, {0, usage ? std::format("{}", *usage) : "none", ""});

    const auto difference = std::chrono::abs((after.steady - before.steady) - (after.awake - before.awake));
    check("E4: without a sleep, the two clocks agree (real clocks)", difference < 500ms, {0, std::format("{}", difference), ""});
}

} // namespace

void runCpuUsageTests()
{
    testUsage();
    testLines();
    testFlushing();
    testSchedule();
    testSessions();
    testFailures();
    testSleep();
    testRealReadings();
}
