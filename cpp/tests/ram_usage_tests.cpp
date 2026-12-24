// Automated tests for RAM usage. IDs such as S3 are rules in docs/specs/ram-usage.md (F6).
// Except where a name says otherwise, the clocks, readings and games are simulated.

#include "clocks.h"
#include "platform.h"
#include "ram_usage.h"
#include "session.h"
#include "simulated_pc.h"
#include "test_helpers.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace
{

using namespace std::chrono_literals;
using Names = std::vector<std::string>;
using Time = SimulatedPc::Time;

constexpr std::uint64_t gb = 1024 * 1024 * 1024;
const std::string start = "Waiting For Game...\nGame Detected: game.exe\n";

// The line for a sample that was due at this time. The usage is everything after the time.
std::string line(const SimulatedPc& pc, Time due, const std::string& usage)
{
    return localTimeText(pc.wallAt(due)) + "  " + usage + "\n";
}

void expectOutput(const std::string& name, SimulatedPc& pc, const std::string& expected)
{
    const Result result = run(pc);
    check(name, result.out == start + expected, result);
}

void testUsage()
{
    const std::optional<RamUsage> usage = ramUsage({16 * gb, 10 * gb});
    check("F6 S2, S3: both values come from usable minus available RAM", usage && usage->percent == 37.5 && usage->gb == 6.0, {});
    const std::optional<RamUsage> full = ramUsage({16 * gb, 0});
    check("F6 S2: no RAM available is 100%", full && full->percent == 100.0 && full->gb == 16.0, {});
    const std::optional<RamUsage> unused = ramUsage({16 * gb, 16 * gb});
    check("F6 S2: all RAM available is 0%, not missing", unused && unused->percent == 0.0 && unused->gb == 0.0, {});
    check("F6 E5: no usable RAM gives no usage", !ramUsage({0, 0}), {});
    check("F6 E5: more available than usable gives no usage", !ramUsage({16 * gb, 16 * gb + 1}), {});
}

void testLines()
{
    {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.load = 0.234;
        pc.at(1500ms, [&] { pc.ram.available = 4 * gb; });
        pc.endAt(2500ms);
        expectOutput("F6 S1: each line shows CPU, then the RAM at that moment", pc,
                     line(pc, 1s, "CPU 23.4%  RAM 37.5% (6.0 GB)") + line(pc, 2s, "CPU 23.4%  RAM 75.0% (12.0 GB)"));
    }
    {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.ram.available = pc.ram.usable;
        pc.endAt(1500ms);
        expectOutput("F6 S1: a 0% reading shows 0.0%, not missing", pc, line(pc, 1s, "CPU 0.0%  RAM 0.0% (0.0 GB)"));
    }
    {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.at(1500ms, [&] { pc.ramFails = true; });
        pc.at(2500ms, [&] { pc.cpuFails = true; });
        pc.at(3500ms, [&] { pc.ramFails = false; });
        pc.at(4500ms, [&] { pc.cpuFails = false; });
        pc.endAt(5500ms);
        expectOutput("F6 E1 to E3: CPU and RAM fail and recover separately", pc,
                     line(pc, 1s, "CPU 0.0%  RAM 37.5% (6.0 GB)") + line(pc, 2s, "CPU 0.0%  RAM not available")
                         + line(pc, 3s, "CPU not available  RAM not available") + line(pc, 4s, "CPU not available  RAM 37.5% (6.0 GB)")
                         + line(pc, 5s, "CPU 0.0%  RAM 37.5% (6.0 GB)"));
    }
    {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.ram = {0, 0};
        pc.at(1500ms, [&] { pc.ram = {16 * gb, 17 * gb}; });
        pc.endAt(2500ms);
        expectOutput("F6 E5: numbers that make no sense are shown as not available", pc,
                     line(pc, 1s, "CPU 0.0%  RAM not available") + line(pc, 2s, "CPU 0.0%  RAM not available"));
    }
    {
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.cpuFails = true;
        pc.at(500ms, [&] { pc.cpuFails = false; });
        pc.endAt(1500ms);
        expectOutput("F6 E4: RAM is shown when the CPU's starting measurement failed", pc,
                     line(pc, 1s, "CPU not available  RAM 37.5% (6.0 GB)"));
    }
    {
        // Asleep from 1.5 to 101.7 seconds. The wait then has 0.5 seconds left, so it ends at 102.2.
        SimulatedPc pc;
        pc.programs = Names{"game.exe"};
        pc.at(1500ms, [&] { pc.sleepFor(100200ms); });
        pc.endAt(102500ms);
        expectOutput("F6 E4: RAM is shown after a sleep, when CPU is missing", pc,
                     line(pc, 1s, "CPU 0.0%  RAM 37.5% (6.0 GB)") + line(pc, 102s, "CPU not available  RAM 37.5% (6.0 GB)"));
    }
}

void testReadings()
{
    // The game is found at 6 seconds, so samples are due at 7, 8, 9 and so on. The next check starts just
    // after 9 seconds and takes 1.7, so the sample at 10 is skipped. Each CPU reading takes 100 ms.
    SimulatedPc pc;
    pc.readTakes = 100ms;
    pc.at(4s, [&] { pc.programs = Names{"game.exe"}; });
    pc.at(7500ms, [&] { pc.listTakes = 1700ms; });
    pc.endAt(12500ms);
    const Result result = run(pc);

    // The CPU's first reading is the session's starting point, which has no RAM reading.
    bool ok = pc.ramReadsStarted.size() == 5 && pc.readsStarted.size() == 6; // Samples at 7, 8, 9, 11 and 12.
    for (std::size_t n = 0; ok && n < pc.ramReadsStarted.size(); ++n)
        ok = pc.ramReadsStarted[n] == pc.readsStarted[n + 1] + pc.readTakes;
    std::string times;
    for (const Time time : pc.ramReadsStarted)
        times += std::format("{} ", std::chrono::duration_cast<std::chrono::milliseconds>(time));
    check("F6 S4: RAM is read once per sample, right after CPU, and never while waiting or for a skipped sample", ok,
          {stillRunning, times + "\n" + result.out, result.err});
}

void testKeptSamples()
{
    SimulatedPc pc;
    const Platform platform = pc.platform();
    std::ostringstream out;
    Session session(platform);
    for (int n = 1; n <= 3; ++n)
    {
        pc.ramFails = n == 2;
        pc.advance(1s);
        session.update(out);
    }
    const std::vector<Sample>& samples = session.samples();
    const auto normal = [](const Sample& sample) { return sample.ram && sample.ram->percent == 37.5 && sample.ram->gb == 6.0; };
    const bool ok = samples.size() == 3 && normal(samples[0]) && !samples[1].ram && samples[1].cpu && normal(samples[2]);
    check("F6 S6, E1: each sample keeps both RAM values, or missing and never 0", ok, {0, out.str(), ""});
    check("F6 S6: a sample takes at most 48 bytes", sizeof(Sample) <= 48, {0, std::format("{} bytes", sizeof(Sample)), ""});
}

void testRealReading()
{
    const std::optional<RamBytes> ram = readRam();
    const std::optional<RamUsage> usage = ram ? ramUsage(*ram) : std::nullopt;
    check("F6 S5: Windows provides RAM numbers that give a usage above 0% (real reading, accuracy not checked)",
          usage && usage->percent > 0 && usage->gb > 0, {0, usage ? std::format("{}% {} GB", usage->percent, usage->gb) : "none", ""});
}

} // namespace

void runRamUsageTests()
{
    testUsage();
    testLines();
    testReadings();
    testKeptSamples();
    testRealReading();
}
