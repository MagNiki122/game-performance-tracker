// The real tracker code with real clocks, but its Windows calls are logged and can be made to go wrong on demand.
// Settings come from environment variables:
//   QA_LOG   file that gets every call: R start end ok (CPU reading) or C start end ok (game check), in seconds
//   QA_CPU   one letter per CPU reading: F fails, anything else works. Later readings work.
//   QA_LIST  the same for game checks.
//   QA_JUMP  "at length": this many seconds after the start, the clocks and CPU times jump as in a sleep (simulated).
#include "clocks.h"
#include "cpu_usage.h"
#include "game_detection.h"
#include "platform.h"
#include "tracker.h"
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>

static std::string env(const char* name)
{
    char* value = nullptr; std::size_t size = 0;
    _dupenv_s(&value, &size, name);
    std::string text = value ? value : "";
    std::free(value);
    return text;
}

int main(int, char** argv)
{
    using namespace std::chrono;
    const std::string cpu = env("QA_CPU"), list = env("QA_LIST"), jump = env("QA_JUMP");
    double jumpAt = 1e18, jumpFor = 0;
    if (!jump.empty()) sscanf_s(jump.c_str(), "%lf %lf", &jumpAt, &jumpFor);
    FILE* log = nullptr;
    if (!env("QA_LOG").empty()) fopen_s(&log, env("QA_LOG").c_str(), "w");
    const auto begin = steady_clock::now();
    const auto secs = [&] { return duration<double>(steady_clock::now() - begin).count(); };
    const auto slept = [&] { return secs() >= jumpAt ? duration_cast<nanoseconds>(duration<double>(jumpFor)) : 0ns; };
    const auto write = [&](char kind, double from, bool ok) {
        if (log) { fprintf(log, "%c %.6f %.6f %d\n", kind, from, secs(), ok); fflush(log); }
    };
    std::size_t reads = 0, checks = 0;
    Platform p;
    p.readCpuTimes = [&]() -> std::optional<CpuTimes> {
        const double from = secs();
        const bool fail = reads < cpu.size() && cpu[reads] == 'F';
        ++reads;
        auto times = fail ? std::nullopt : ::readCpuTimes();
        if (times) times->total += static_cast<std::uint64_t>(slept().count() / 100 * 12); // As if fully busy.
        write('R', from, times.has_value());
        return times;
    };
    p.listPrograms = [&]() -> ProgramNames {
        const double from = secs();
        const bool fail = checks < list.size() && list[checks] == 'F';
        ++checks;
        auto names = fail ? std::nullopt : ::listRunningPrograms();
        write('C', from, names.has_value());
        return names;
    };
    p.readClocks = [&] {
        Clocks c = ::readClocks();
        c.steady += duration_cast<steady_clock::duration>(slept());
        c.wall += duration_cast<system_clock::duration>(slept());
        return c;
    };
    return runTracker(std::filesystem::path(argv[0]).parent_path() / "games.txt", std::cout, std::cerr, p);
}
