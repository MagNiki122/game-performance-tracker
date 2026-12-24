#pragma once

#include <cstdint>
#include <optional>

// How long the whole PC's processors have run since it started, added together, in units of 100 ns.
struct CpuTimes
{
    std::uint64_t idle;
    std::uint64_t total; // Includes idle.
};

// Asks Windows for the times so far, or returns nothing if Windows couldn't provide them.
std::optional<CpuTimes> readCpuTimes();

// The percentage of time the processors were busy between two readings, from 0 to 100.
// Returns nothing if the times didn't move forward, because then there is nothing to measure.
std::optional<double> cpuUsage(const CpuTimes& earlier, const CpuTimes& later);
