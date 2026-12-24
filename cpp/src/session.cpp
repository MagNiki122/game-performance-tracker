#include "session.h"

#include "clocks.h"
#include "cpu_usage.h"
#include "platform.h"
#include "ram_usage.h"

#include <chrono>
#include <format>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace
{

using namespace std::chrono_literals;

// A sample that would start later than this is skipped.
constexpr auto maxLateness = 500ms;

// The clocks are read one after the other, so they can differ a little without a sleep.
constexpr auto shortestSleep = 1s;

// Smaller changes to the PC's clock are ignored.
constexpr auto smallestClockChange = 500ms;

std::chrono::nanoseconds timeAsleep(const Clocks& clocks)
{
    return clocks.steady.time_since_epoch() - clocks.awake;
}

} // namespace

Session::Session(const Platform& platform) : platform_(platform)
{
    const Clocks now = platform_.readClocks();
    start_ = now.steady;
    wallStart_ = now.wall;
    measure(now); // The starting point for sample 1, so there is no usage to show yet.
}

void Session::update(std::ostream& out)
{
    const Clocks now = platform_.readClocks();
    while (now.steady - nextDue() > maxLateness)
        ++nextOffset_;

    if (now.steady < nextDue())
    {
        // After a sleep, start measuring afresh at once, so that the next sample has something to compare with.
        if (sleptSinceMeasurement(now))
            measure(now);
        return;
    }

    Sample sample{dueTime(now), measure(now), std::nullopt};
    if (const std::optional<RamBytes> ram = platform_.readRam())
        sample.ram = ramUsage(*ram);
    ++nextOffset_;
    samples_.push_back(sample);

    const std::string cpu = sample.cpu ? std::format("{:.1f}%", *sample.cpu) : "not available";
    const std::string ram = sample.ram ? std::format("{:.1f}% ({:.1f} GB)", sample.ram->percent, sample.ram->gb) : "not available";
    out << localTimeText(sample.time) << "  CPU " << cpu << "  RAM " << ram << '\n' << std::flush;
}

// Returns the usage since the last measurement that worked, or nothing if there isn't one to
// compare with, Windows couldn't provide the times, or the PC slept in between.
std::optional<double> Session::measure(const Clocks& now)
{
    const std::optional<CpuTimes> times = platform_.readCpuTimes();
    if (!times)
        return std::nullopt;

    // The clocks are read again in case the PC fell asleep after now. Keeping the earlier
    // clocks means that such a sleep is noticed next time too, whichever side of the reading it was.
    std::optional<double> usage;
    if (last_ && !sleptSinceMeasurement(platform_.readClocks()))
        usage = cpuUsage(last_->times, *times);
    last_ = Measurement{*times, timeAsleep(now)};
    return usage;
}

bool Session::sleptSinceMeasurement(const Clocks& now) const
{
    return last_ && timeAsleep(now) - last_->asleep >= shortestSleep;
}

// What the PC's clock showed when the next sample was due. Seconds are counted from the start
// instead of read each time, because tiny differences could show one second twice and miss another.
std::chrono::system_clock::time_point Session::dueTime(const Clocks& now)
{
    const auto lateness = std::chrono::duration_cast<std::chrono::system_clock::duration>(now.steady - nextDue());
    const auto clockChange = (now.wall - lateness) - (wallStart_ + nextOffset_);
    if (std::chrono::abs(clockChange) >= smallestClockChange)
        wallStart_ += clockChange;
    return wallStart_ + nextOffset_;
}
