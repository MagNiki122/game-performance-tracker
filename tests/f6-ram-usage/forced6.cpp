// The real tracker code with logged and changeable Windows calls (QA for F6).
// No arguments: the whole tracker with real clocks. Settings are environment variables:
//   QA_LOG   gets every call, in seconds: "R start end ok" (CPU), "M start end ok usable available" (RAM), "C start end ok" (check)
//   QA_CPU   one letter per CPU reading: F fails, anything else is a real reading
//   QA_RAM   one letter per RAM reading: F fails, Z no usable RAM, M one byte more available than usable, else a real reading
//   QA_SLOW  milliseconds that each check takes from the third one on
//   QA_JUMP  "at length" in seconds: the clocks jump as in a sleep (simulated)
// "fuzz <samples> <seed>": one session on simulated clocks with random RAM sizes and failures. Prints per sample
//   "IN cpuOk ramOk usable available", the tracker's line, and then "KEPT cpu percent gb" for every kept sample.
#include "clocks.h"
#include "cpu_usage.h"
#include "game_detection.h"
#include "platform.h"
#include "ram_usage.h"
#include "session.h"
#include "tracker.h"
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <thread>
using namespace std::chrono;

static std::string env(const char* name)
{
    char* value = nullptr; std::size_t size = 0;
    _dupenv_s(&value, &size, name);
    std::string text = value ? value : "";
    std::free(value);
    return text;
}

static int fuzz(int count, unsigned seed)
{
    std::mt19937_64 rng(seed); std::int64_t t = 0; std::uint64_t busy = 0; int cpuReads = 0, ramReads = 0; bool cpuOk = true, ramOk = true; RamBytes ram{};
    Platform p;
    p.readCpuTimes = [&]() -> std::optional<CpuTimes> { ++cpuReads; if (!cpuOk) return std::nullopt; return CpuTimes{static_cast<std::uint64_t>(t) * 12 - busy, static_cast<std::uint64_t>(t) * 12}; };
    p.readRam = [&]() -> std::optional<RamBytes> { ++ramReads; if (!ramOk) return std::nullopt; return ram; };
    p.readClocks = [&] { Clocks c{}; c.steady = steady_clock::time_point(500h + 100ns * t); c.awake = 30h + 100ns * t; c.wall = system_clock::time_point(duration_cast<system_clock::duration>(490000h + 100ns * t)); return c; };
    Session session(p); std::ostringstream out;
    for (int i = 0; i < count; ++i)
    {
        t += 10'000'000; busy += rng() % 120'000'000; cpuOk = rng() % 5 != 0; ramOk = rng() % 5 != 0;
        const std::uint64_t most = i % 3 == 0 ? 1ull << (rng() % 45) : (4ull + rng() % 508) << 30;
        ram.usable = rng() % 12 == 0 ? 0 : 1 + rng() % most;
        const auto kind = rng() % 12;
        ram.available = kind == 0 ? ram.usable : kind == 1 ? 0 : kind == 2 ? ram.usable + 1 : kind == 3 ? ram.usable + rng() % most : rng() % (ram.usable + 1);
        const int before = ramReads; out.str("");
        session.update(out);
        printf("IN %d %d %llu %llu %d\n%s", cpuOk, ramOk, ram.usable, ram.available, ramReads - before, out.str().c_str());
    }
    for (const Sample& s : session.samples())
        printf("KEPT %lld %.17g %.17g %.17g\n", static_cast<long long>(duration_cast<seconds>(s.time.time_since_epoch()).count()), s.cpu.value_or(-1), s.ram ? s.ram->percent : -1, s.ram ? s.ram->gb : -1);
    printf("SIZE %zu\n", sizeof(Sample));
    return 0;
}

int main(int argc, char** argv)
{
    if (argc > 3) return fuzz(std::atoi(argv[2]), static_cast<unsigned>(std::atoi(argv[3])));
    const std::string cpu = env("QA_CPU"), ram = env("QA_RAM"), slow = env("QA_SLOW"), jump = env("QA_JUMP");
    double jumpAt = 1e18, jumpFor = 0;
    if (!jump.empty()) sscanf_s(jump.c_str(), "%lf %lf", &jumpAt, &jumpFor);
    FILE* log = nullptr;
    if (!env("QA_LOG").empty()) fopen_s(&log, env("QA_LOG").c_str(), "w");
    const auto begin = steady_clock::now();
    const auto secs = [&] { return duration<double>(steady_clock::now() - begin).count(); };
    const auto slept = [&] { return secs() >= jumpAt ? duration_cast<nanoseconds>(duration<double>(jumpFor)) : 0ns; };
    std::size_t reads = 0, ramReads = 0, checks = 0;
    Platform p;
    p.readCpuTimes = [&]() -> std::optional<CpuTimes> {
        const double from = secs(); const bool fail = reads < cpu.size() && cpu[reads] == 'F'; ++reads;
        const auto times = fail ? std::nullopt : ::readCpuTimes();
        if (log) { fprintf(log, "R %.6f %.6f %d\n", from, secs(), times.has_value()); fflush(log); }
        return times;
    };
    p.readRam = [&]() -> std::optional<RamBytes> {
        const double from = secs(); const char how = ramReads < ram.size() ? ram[ramReads] : '.'; ++ramReads;
        auto now = how == 'F' ? std::nullopt : ::readRam();
        if (how == 'Z') now = RamBytes{0, 0};
        if (how == 'M') now->available = now->usable + 1;
        if (log) { fprintf(log, "M %.6f %.6f %d %llu %llu\n", from, secs(), now.has_value(), now ? now->usable : 0, now ? now->available : 0); fflush(log); }
        return now;
    };
    p.listPrograms = [&]() -> ProgramNames {
        const double from = secs(); auto names = ::listRunningPrograms();
        if (++checks > 2 && !slow.empty()) std::this_thread::sleep_for(milliseconds(std::atoi(slow.c_str())));
        if (log) { fprintf(log, "C %.6f %.6f %d\n", from, secs(), names.has_value()); fflush(log); }
        return names;
    };
    p.readClocks = [&] { Clocks c = ::readClocks(); c.steady += duration_cast<steady_clock::duration>(slept()); c.wall += duration_cast<system_clock::duration>(slept()); return c; };
    return runTracker(std::filesystem::path(argv[0]).parent_path() / "games.txt", std::cout, std::cerr, p);
}
