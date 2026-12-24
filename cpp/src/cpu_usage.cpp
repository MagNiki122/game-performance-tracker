#include "cpu_usage.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <optional>

namespace
{

std::uint64_t toNumber(const FILETIME& time)
{
    return (static_cast<std::uint64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
}

} // namespace

std::optional<CpuTimes> readCpuTimes()
{
    FILETIME idle{};
    FILETIME kernel{};
    FILETIME user{};
    if (!GetSystemTimes(&idle, &kernel, &user))
        return std::nullopt;
    return CpuTimes{toNumber(idle), toNumber(kernel) + toNumber(user)}; // Kernel time already includes idle time.
}

std::optional<double> cpuUsage(const CpuTimes& earlier, const CpuTimes& later)
{
    if (later.total <= earlier.total || later.idle < earlier.idle)
        return std::nullopt;

    const std::uint64_t total = later.total - earlier.total;
    // Windows doesn't update every time at exactly the same moment, so idle can come out slightly above the total.
    const std::uint64_t idle = std::min(later.idle - earlier.idle, total);
    return 100.0 * static_cast<double>(total - idle) / static_cast<double>(total);
}
