#pragma once

#include "clocks.h"
#include "cpu_usage.h"
#include "game_detection.h"
#include "platform.h"
#include "ram_usage.h"
#include "test_helpers.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

// A pretend PC for the tests. Its clocks move only when something waits or takes time, so a long
// session runs in an instant, and the same way every time.
class SimulatedPc
{
public:
    using Time = std::chrono::nanoseconds; // Counted from when the test starts.

    ProgramNames programs = std::vector<std::string>{}; // nullopt means Windows fails to list them.
    double load = 0;                                    // How busy the CPU is, from 0 to 1.
    bool cpuFails = false;
    RamBytes ram{16ull << 30, 10ull << 30}; // 16 GB usable and 10 GB available, so 37.5% (6.0 GB) in use.
    bool ramFails = false;
    Time listTakes{0};
    Time readTakes{0};
    bool countersReadFirst = false; // Whether a reading gets the counters as it starts, instead of as it ends.
    Time waitsOverrun{0};           // How much longer than asked every wait takes, as on a real PC.
    std::vector<Time> readsStarted; // CPU readings.
    std::vector<Time> ramReadsStarted;
    std::vector<Time> checksStarted;
    std::vector<Time> checksEnded;

    // Does something once this much time has passed.
    void at(Time time, std::function<void()> action) { actions_.emplace(time, std::move(action)); }
    // Ends the test at this time.
    void endAt(Time time)
    {
        at(time, [] { throw EndOfTest(); });
    }

    // While asleep, the CPU counters jump as if fully busy, so a reading that covers it stands out.
    void sleepFor(Time time)
    {
        steady_ += time;
        wall_ += time;
        addCpuTime(time, 1);
    }
    void changeWallClock(Time change) { wall_ += change; }
    std::chrono::system_clock::time_point wallAt(Time time) const
    {
        return std::chrono::time_point_cast<std::chrono::system_clock::duration>(wallStart_ + time);
    }

    void advance(Time time)
    {
        while (!actions_.empty() && actions_.begin()->first <= steady_ + time)
        {
            const Time step = std::max(actions_.begin()->first - steady_, Time{0});
            pass(step);
            time -= step;
            const std::function<void()> action = std::move(actions_.begin()->second);
            actions_.erase(actions_.begin());
            action();
        }
        pass(time);
    }

    // The simulated PC must outlive the platform.
    Platform platform()
    {
        Platform platform;
        platform.listPrograms = [this] {
            checksStarted.push_back(steady_);
            advance(listTakes);
            checksEnded.push_back(steady_);
            return programs;
        };
        platform.readCpuTimes = [this]() -> std::optional<CpuTimes> {
            readsStarted.push_back(steady_);
            const CpuTimes atStart = cpu_;
            advance(readTakes);
            if (cpuFails)
                return std::nullopt;
            return countersReadFirst ? atStart : cpu_;
        };
        platform.readRam = [this]() -> std::optional<RamBytes> {
            ramReadsStarted.push_back(steady_);
            if (ramFails)
                return std::nullopt;
            return ram;
        };
        platform.readClocks = [this] {
            Clocks clocks{};
            // The offsets make sure that nothing depends on the clocks starting at 0 or together.
            clocks.steady = std::chrono::steady_clock::time_point(std::chrono::hours(50) + steady_);
            clocks.awake = std::chrono::hours(20) + awake_;
            clocks.wall = std::chrono::time_point_cast<std::chrono::system_clock::duration>(wall_);
            return clocks;
        };
        platform.wait = [this](Time time) { advance(time + waitsOverrun); };
        return platform;
    }

private:
    void pass(Time time)
    {
        steady_ += time;
        awake_ += time;
        wall_ += time;
        addCpuTime(time, load);
    }
    void addCpuTime(Time time, double busy)
    {
        const std::int64_t total = time.count() / 100;
        cpu_.total += static_cast<std::uint64_t>(total);
        cpu_.idle += static_cast<std::uint64_t>(std::llround(static_cast<double>(total) * (1 - busy)));
    }

    // 2026-12-24 20:15:02.9 UTC.
    const std::chrono::sys_time<Time> wallStart_ = std::chrono::sys_days(std::chrono::year(2026) / 12 / 24)
        + std::chrono::hours(20) + std::chrono::minutes(15) + std::chrono::milliseconds(2900);
    Time steady_{0};
    Time awake_{0};
    std::chrono::sys_time<Time> wall_ = wallStart_;
    CpuTimes cpu_{1'000'000'000, 5'000'000'000};
    std::multimap<Time, std::function<void()>> actions_;
};

// Runs the tracker's loop on a simulated PC until the test's end time, and returns its output.
inline Result run(SimulatedPc& pc, const std::vector<std::string>& games = {"game.exe"})
{
    std::ostringstream out;
    std::ostringstream err;
    try
    {
        watchGames(games, pc.platform(), std::chrono::seconds(3), out, err);
    }
    catch (const EndOfTest&)
    {
    }
    return {stillRunning, out.str(), err.str()};
}
