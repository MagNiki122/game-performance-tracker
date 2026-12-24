#pragma once

#include "clocks.h"
#include "cpu_usage.h"
#include "platform.h"
#include "ram_usage.h"

#include <chrono>
#include <iosfwd>
#include <optional>
#include <vector>

struct Sample
{
    std::chrono::system_clock::time_point time; // When the sample was due.
    std::optional<double> cpu;                  // Percent, or nothing if the reading is missing.
    std::optional<RamUsage> ram;                // Nothing if the reading is missing.
};
static_assert(sizeof(Sample) <= 48); // The memory limit for long sessions, F6 S6.

// The samples of one game, from when it was detected until it closed.
// Sample N is due N seconds after the session was created, however late earlier samples were.
class Session
{
public:
    // Starts the session now. The platform must outlive the session.
    explicit Session(const Platform& platform);

    // Call this whenever the tracker wakes up. If a sample is due, it is taken, kept and printed.
    void update(std::ostream& out);

    std::chrono::steady_clock::time_point nextDue() const { return start_ + nextOffset_; }
    const std::vector<Sample>& samples() const { return samples_; }

private:
    struct Measurement
    {
        CpuTimes times;
        std::chrono::nanoseconds asleep; // How long the PC had slept by then. Only changes in it mean anything.
    };

    std::optional<double> measure(const Clocks& now);
    bool sleptSinceMeasurement(const Clocks& now) const;
    std::chrono::system_clock::time_point dueTime(const Clocks& now);

    const Platform& platform_;
    std::chrono::steady_clock::time_point start_;
    std::chrono::system_clock::time_point wallStart_; // What the PC's clock would show at start_.
    std::chrono::seconds nextOffset_{1};              // When the next sample is due, counted from start_.
    std::optional<Measurement> last_;                 // The last one that worked, which the next is compared with.
    std::vector<Sample> samples_;
};
