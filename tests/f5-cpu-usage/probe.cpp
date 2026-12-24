// Random sessions on QA's own simulated PC, checked against S1 to S3, S5, S6, S9 and E1 to E5.
//   probe fuzz <runs>       random delays, failures, sleeps of 2 to 300 s, clock steps, closes and switches
//   probe short             sleeps of 0.3 to 1.5 s, one line of results per length (E4 boundary)
//   probe order             game check times when readings are slow (S10)
//   probe memory <file>     the whole tracker loop for a simulated 10 hours; prints this process's real memory.
//                           Add 'waiting' for a control that never finds a game.
#include "clocks.h"
#include "cpu_usage.h"
#include "game_detection.h"
#include "platform.h"
#include "session.h"
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <fstream>
#include <functional>
#include <map>
#include <new>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <vector>
#pragma comment(lib, "psapi.lib")
using namespace std::chrono;
using std::int64_t;
static std::int64_t live = 0, highest = 0; // Bytes the C++ code has allocated.
void* operator new(std::size_t n) { void* p = std::malloc(n ? n : 1); if (!p) throw std::bad_alloc(); live += _msize(p); highest = std::max(highest, live); return p; }
void operator delete(void* p) noexcept { if (p) live -= _msize(p); std::free(p); }
void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
struct End {};
struct Read { int64_t start, end; bool ok; double busy, total; int64_t asleep; std::size_t outSize; bool sleptDuring; };
struct Block { int64_t from, to; };

struct Pc // Times are in microseconds. The CPU is busy by an amount that changes every 700 ms, and fully busy while asleep.
{
    int64_t t = 0, asleep = 0, wallExtra = 0, end = 0;
    std::multimap<int64_t, int64_t> sleeps; // when, how long
    std::mt19937 rng;
    double busy = 0, total = 0;
    bool idle = false;
    double loadAt(int64_t x) const { return idle ? 0 : ((x / 700'000) * 7919 % 101) / 100.0; }
    void run(int64_t d) { while (d > 0) { const int64_t s = std::min(d, 700'000 - t % 700'000); busy += loadAt(t) * s; total += s; t += s; d -= s; } }
    bool pass(int64_t d) // Returns true if it slept.
    {
        bool slept = false;
        while (!sleeps.empty() && sleeps.begin()->first <= t + d)
        {
            const int64_t s = std::max<int64_t>(0, sleeps.begin()->first - t), len = sleeps.begin()->second;
            sleeps.erase(sleeps.begin());
            run(s); d -= s; t += len; asleep += len; busy += len; total += len; slept = true;
        }
        run(d);
        if (t >= end) throw End{};
        return slept;
    }
};

static const system_clock::time_point wall0 = sys_days(year(2026) / 12 / 24) + 9h + 412ms;
static std::string shown(int64_t us) { return localTimeText(wall0 + duration_cast<system_clock::duration>(microseconds(us))); }

struct World
{
    Pc pc; std::ostringstream out, err; std::vector<Read> reads; std::vector<Block> blocks, checks;
    std::function<int64_t()> listTime = [] { return 0; }, readTime = [] { return 0; };
    std::function<bool()> cpuFails = [] { return false; }, listFails = [] { return false; };
    std::function<std::vector<std::string>()> names = [] { return std::vector<std::string>{"a.exe"}; };
    Platform platform()
    {
        Platform p;
        p.listPrograms = [this]() -> ProgramNames { const int64_t s = pc.t; pc.pass(listTime()); blocks.push_back({s, pc.t}); checks.push_back({s, pc.t});
            if (listFails()) return std::nullopt; return names(); };
        p.readCpuTimes = [this]() -> std::optional<CpuTimes> { const int64_t s = pc.t; const auto size = static_cast<std::size_t>(out.tellp());
            const int64_t before = pc.asleep; pc.pass(readTime()); blocks.push_back({s, pc.t}); const bool ok = !cpuFails();
            reads.push_back({s, pc.t, ok, pc.busy, pc.total, pc.asleep, size, pc.asleep != before});
            if (!ok) return std::nullopt;
            return CpuTimes{static_cast<std::uint64_t>((pc.total - pc.busy) * 120), static_cast<std::uint64_t>(pc.total * 120)}; };
        p.readClocks = [this] { Clocks c{}; c.steady = steady_clock::time_point(500h + microseconds(pc.t)); c.awake = 30h + microseconds(pc.t - pc.asleep);
            c.wall = wall0 + duration_cast<system_clock::duration>(microseconds(pc.t)); return c; };
        p.wait = [this](nanoseconds d) { const int64_t s = pc.t; if (pc.pass(ceil<microseconds>(d).count())) blocks.push_back({s, pc.t}); };
        return p;
    }
    void go(std::vector<std::string> games = {"a.exe"}) { try { watchGames(games, platform(), 3s, out, err); } catch (const End&) {} }
};

static int lines = 0, skips = 0, missing = 0, sessions = 0, afterSleepInReading = 0;
static std::string verify(const World& w)
{
    // Rebuilds what every line must be from the log of readings, using only the spec.
    std::istringstream in(w.out.str()); std::string line; std::size_t pos = 0;
    bool open = false; std::optional<Read> last; int64_t start = 0, n = 0; std::size_t r = 0;
    const auto coveredAll = [&](int64_t a, int64_t b) { for (const auto& k : w.blocks) if (k.from <= a && k.to >= b) return true;
        int64_t x = a; for (const auto& k : w.blocks) if (k.from <= x && k.to > x) x = k.to; return x >= b; };
    while (std::getline(in, line))
    {
        const std::size_t before = pos; pos += line.size() + 1;
        if (line.starts_with("Game Detected: "))
        {
            // The starting reading must be the first after this line (S5).
            while (r < w.reads.size() && w.reads[r].outSize < pos) ++r;
            if (r == w.reads.size()) return "";
            start = w.reads[r].start; n = 0; open = true; last.reset(); ++sessions;
            if (w.reads[r].ok) last = w.reads[r];
            ++r;
        }
        else if (line == "Application Closed" || line == "Waiting For Game...") open = false;
        else if (line.find("  CPU ") != std::string::npos)
        {
            if (!open) return "S9: line while waiting: " + line;
            // Readings before the one for this line (E4 restarts), then the one for it: the last with this output size.
            while (r + 1 < w.reads.size() && w.reads[r + 1].outSize == before) { if (w.reads[r].ok) last = w.reads[r]; ++r; }
            if (r >= w.reads.size() || w.reads[r].outSize != before) return "S5: no reading for: " + line;
            const Read now = w.reads[r++];
            const int64_t due = (now.start - start) / 1'000'000; // The newest sample that is due.
            if (now.start - start - due * 1'000'000 > 500'000) return "S2: started more than 0.5 s late: " + line;
            if (due <= n) return "S2: same sample twice: " + line;
            for (int64_t k = n + 1; k < due; ++k, ++skips)
                if (!coveredAll(start + k * 1'000'000, start + k * 1'000'000 + 500'000)) return "S3: skipped without a delay before: " + line;
            n = due;
            std::string usage = "not available";
            if (now.ok && last && last->asleep == now.asleep && now.total > last->total)
                usage = std::format("{:.1f}%", 100 * (now.busy - last->busy) / (now.total - last->total));
            else ++missing;
            // A sleep during the previous reading: the tracker can't tell on which side of it Windows took the times,
            // so a missing value is accepted here too, and counted. The spec doesn't cover this case.
            const bool unsure = last && last->sleptDuring;
            if (now.ok) last = now;
            const std::string want = shown(start + due * 1'000'000) + "  CPU " + usage;
            ++lines;
            if (line != want)
            {
                if (unsure && line == shown(start + due * 1'000'000) + "  CPU not available") { ++afterSleepInReading; continue; }
                double a = -1, b = -2; // Rounding may differ in the last digit.
                if (line.substr(0, 14) == want.substr(0, 14) && sscanf_s(line.c_str() + 14, "%lf", &a) == 1 && sscanf_s(want.c_str() + 14, "%lf", &b) == 1 && std::abs(a - b) < 0.11) continue;
                return "got '" + line + "', expected '" + want + "'";
            }
        }
    }
    return "";
}

int main(int argc, char** argv)
{
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "fuzz")
    {
        const int runs = std::atoi(argv[2]); int bad = 0;
        for (int seed = 0; seed < runs; ++seed)
        {
            World w; auto& g = w.pc.rng; g.seed(seed); w.pc.end = 120'000'000;
            const auto u = [&g](int64_t a, int64_t b) { return a + static_cast<int64_t>(g() % static_cast<unsigned>(b - a + 1)); };
            const int kind = seed % 6;
            w.listTime = [=, &g] { return kind == 1 ? static_cast<int64_t>(g() % 1'800'000) : static_cast<int64_t>(g() % 40'000); };
            w.readTime = [=, &g] { return kind == 2 ? static_cast<int64_t>(g() % 900'000) : static_cast<int64_t>(g() % 10'000); };
            if (kind == 3) w.cpuFails = [&g] { return g() % 3 == 0; };
            if (kind == 5) w.listFails = [&g] { return g() % 2 == 0; };
            if (kind >= 4) for (int i = 0; i < 3; ++i) { const int64_t len = u(2'000'000, 300'000'000); w.pc.sleeps.emplace(u(0, 110'000'000), len); }
            if (kind >= 4) w.pc.end = 1'100'000'000;
            const int64_t phase = u(0, 30'000'000);
            w.names = [&w, phase, kind] { const int64_t k = (w.pc.t + phase) / 17'000'000 % 4; std::vector<std::string> v;
                if (kind == 0 || kind == 4) return std::vector<std::string>{"b.exe"};
                if (k == 1 || k == 2) v.push_back("b.exe"); if (k == 2 || k == 3) v.push_back("A.exe"); return v; };
            w.go({"a.exe", "b.exe"});
            const std::string problem = verify(w);
            if (!problem.empty() && ++bad <= 5) printf("seed %d kind %d: %s\n", seed, kind, problem.c_str());
        }
        printf("%d runs, %d with a problem; %d sessions, %d lines, %d missing, %d skipped, %d extra missing after a sleep during a reading\n", runs, bad, sessions, lines, missing, skips, afterSleepInReading);
        return bad != 0;
    }
    if (mode == "short")
    {
        for (const int ms : {300, 500, 900, 999, 1000, 1001, 1100, 1500, 3000})
        {
            World w; w.pc.idle = true; w.pc.end = 9'000'000; w.pc.sleeps.emplace(3'400'000, ms * 1000); w.go();
            std::string s; std::istringstream in(w.out.str()); std::string l;
            while (std::getline(in, l)) if (l.find("CPU") != std::string::npos) s += l.substr(6, 2) + l.substr(13) + " | ";
            printf("sleep %4d ms: %s\n", ms, s.c_str());
        }
        return 0;
    }
    if (mode == "order")
    {
        for (const int readMs : {0, 95, 338})
        {
            World w; w.pc.end = 30'000'000; w.listTime = [] { return 20'000; }; w.readTime = [=] { return readMs * 1000; }; w.go();
            std::string s; for (std::size_t i = 1; i < w.checks.size(); ++i) s += std::format("{:.3f} ", (w.checks[i].from - w.checks[i - 1].to) / 1e6);
            printf("reading %3d ms: seconds from the end of a check to the next: %s\n", readMs, s.c_str());
        }
        return 0;
    }
    if (mode == "memory")
    {
        const auto memory = [] { PROCESS_MEMORY_COUNTERS_EX m{}; GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m); return m; };
        std::ofstream file(argv[2]); std::ostringstream err; Platform p; std::int64_t t = 0; const double first = memory().PrivateUsage / 1048576.0;
        const auto real = p.listPrograms; int checks = 0; ProgramNames names; int k = 0; std::uint64_t samples = 0;
        p.listPrograms = [&] { if (checks++ < 50) { names = real(); if (argc < 4) names->push_back("a.exe"); } return names; };
        p.readClocks = [&] { Clocks c = ::readClocks(); c.steady = steady_clock::time_point(500h + nanoseconds(t)); c.awake = 30h + nanoseconds(t); c.wall = wall0 + duration_cast<system_clock::duration>(nanoseconds(t)); return c; };
        p.readCpuTimes = [&] { ++samples; return ::readCpuTimes(); }; // Real readings; back to back, so many show no time passed.
        p.wait = [&](nanoseconds d) { t += d.count(); if (t / 3'600'000'000'000 > k) { ++k; printf("simulated hour %2d: %.2f MB private, %.2f MB allocated by the code\n", k, memory().PrivateUsage / 1048576.0, live / 1048576.0); } if (t > 36'000'500'000'000) throw End{}; };
        try { watchGames({"a.exe"}, p, 3s, file, err); } catch (const End&) {}
        printf("sample %zu bytes; readings %llu; private at start %.2f MB; highest %.2f MB; highest allocated by the code %.2f MB\n", sizeof(Sample), samples, first, memory().PeakPagefileUsage / 1048576.0, highest / 1048576.0);
        return 0;
    }
    return 2;
}
