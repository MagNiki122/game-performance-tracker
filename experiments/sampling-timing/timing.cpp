// Throwaway experiment for F5. Never copy this into the app.
//
//   timing <seconds>     runs one loop like design A and prints how long its steps took
//   timing load <secs>   keeps every logical processor busy, then stops by itself
//   timing sleep <secs>  compares two clocks once a second, to see whether they show a sleep
//
// It uses the app's own listRunningPrograms, so the game check is the real one. It opens no other process.

#include "game_detection.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

using Clock = std::chrono::steady_clock;
using std::chrono::seconds;

double ms(Clock::duration d) { return std::chrono::duration<double, std::milli>(d).count(); }
std::uint64_t ticks(const FILETIME& t) { return (std::uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; }

// Time since the PC started without time asleep, in milliseconds.
double awakeMs()
{
    ULONGLONG t = 0;
    QueryUnbiasedInterruptTime(&t);
    return double(t) / 1e4;
}

double ownCpuMs()
{
    FILETIME created, exited, kernel, user;
    GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user);
    return double(ticks(kernel) + ticks(user)) / 1e4;
}

double privateKb()
{
    PROCESS_MEMORY_COUNTERS_EX m{};
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof(m));
    return double(m.PrivateUsage) / 1024;
}

void show(const std::string& name, std::vector<double> v)
{
    if (v.empty()) return;
    std::sort(v.begin(), v.end());
    double sum = 0;
    for (double x : v) sum += x;
    const auto at = [&](double share) { return v[std::min(v.size() - 1, std::size_t(share * double(v.size())))]; };
    std::cerr << std::format("{:<22} n={:<4} average={:.3f} median={:.3f} p99={:.3f} max={:.3f} ms, over 500 ms: {}\n", name, v.size(),
                             sum / double(v.size()), at(0.5), at(0.99), v.back(), std::count_if(v.begin(), v.end(), [](double x) { return x > 500; }));
}

int load(int secs)
{
    std::atomic<bool> stop = false;
    std::vector<std::jthread> threads;
    for (DWORD i = 0; i < GetActiveProcessorCount(ALL_PROCESSOR_GROUPS); ++i)
        threads.emplace_back([&] { while (!stop.load(std::memory_order_relaxed)) {} });
    std::this_thread::sleep_for(seconds(secs));
    stop = true;
    return 0;
}

int sleepTest(int secs)
{
    const auto start = Clock::now();
    const double awake = awakeMs();
    double previous = 0;
    for (int i = 0; i < secs; ++i)
    {
        std::this_thread::sleep_for(seconds(1));
        const double asleep = ms(Clock::now() - start) - (awakeMs() - awake);
        if (asleep - previous > 500)
            std::cout << std::format("The clocks show a sleep of {:.1f} seconds\n", (asleep - previous) / 1000) << std::flush;
        previous = asleep;
    }
    std::cout << std::format("Finished. Total sleep the clocks show: {:.1f} seconds\n", previous / 1000);
    return 0;
}

int main(int count, char* arguments[])
{
    const std::string mode = count > 1 ? arguments[1] : "";
    if (count > 2 && mode == "load") return load(std::atoi(arguments[2]));
    if (count > 2 && mode == "sleep") return sleepTest(std::atoi(arguments[2]));
    const int secs = std::atoi(mode.c_str());
    if (secs < 1) return 2;

    SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED | ES_DISPLAY_REQUIRED); // Stops idle sleep, only while this runs.
    std::vector<double> late, reading, checking, blocked, checkGap;
    int skipped = 0, failedReadings = 0, failedChecks = 0;
    FILETIME idle0, kernel0, user0;
    if (!GetSystemTimes(&idle0, &kernel0, &user0)) return 1;
    const auto idleFirst = idle0, kernelFirst = kernel0, userFirst = user0;

    const double cpuBefore = ownCpuMs(), awakeBefore = awakeMs(), memoryBefore = privateKb();
    const auto start = Clock::now();
    auto nextCheck = start;
    int n = 1;
    while (n <= secs)
    {
        const auto sampleDue = start + seconds(n);
        std::this_thread::sleep_until(std::min(sampleDue, nextCheck));
        auto now = Clock::now();
        if (now >= sampleDue)
        {
            const double lateness = ms(now - sampleDue);
            late.push_back(lateness);
            if (lateness > 500) ++skipped;
            else
            {
                FILETIME idle, kernel, user;
                const BOOL ok = GetSystemTimes(&idle, &kernel, &user);
                reading.push_back(ms(Clock::now() - now));
                if (ok)
                {
                    const double total = double(ticks(kernel) - ticks(kernel0) + ticks(user) - ticks(user0));
                    const double busy = total - double(ticks(idle) - ticks(idle0));
                    std::cout << std::format("{:>8}  CPU {:.1f}%\n", n, total > 0 ? 100 * busy / total : 0) << std::flush;
                    idle0 = idle; kernel0 = kernel; user0 = user;
                }
                else ++failedReadings;
            }
            ++n;
        }
        now = Clock::now();
        if (now >= nextCheck)
        {
            blocked.push_back(ms(now - nextCheck));
            if (!listRunningPrograms()) ++failedChecks;
            const auto end = Clock::now();
            checking.push_back(ms(end - now));
            nextCheck = end + seconds(3);
        }
    }
    const double elapsed = ms(Clock::now() - start), cpu = ownCpuMs() - cpuBefore;
    const double total = double(ticks(kernel0) - ticks(kernelFirst) + ticks(user0) - ticks(userFirst));
    const DWORD processors = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    show("sample starts late", late);
    show("CPU reading takes", reading);
    show("game check takes", checking);
    show("game check starts late", blocked);
    std::cerr << std::format("skipped samples: {} of {}, failed readings: {}, failed checks: {}\n", skipped, secs, failedReadings, failedChecks)
              << std::format("own CPU: {:.0f} ms in {:.0f} s = {:.3f}% of one core, {:.4f}% of the PC ({} logical processors)\n", cpu, elapsed / 1000,
                             100 * cpu / elapsed, 100 * cpu / elapsed / processors, processors)
              << std::format("private memory: {:.0f} KB before, {:.0f} KB after\n", memoryBefore, privateKb())
              << std::format("whole PC busy on average: {:.1f}%\n", 100 * (total - double(ticks(idle0) - ticks(idleFirst))) / total)
              << std::format("asleep during the run: {:.1f} s\n", (elapsed - (awakeMs() - awakeBefore)) / 1000);
    return 0;
}
