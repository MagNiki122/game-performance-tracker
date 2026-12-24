#include "ram_usage.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <optional>

std::optional<RamBytes> readRam()
{
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status); // Windows refuses the call without this.
    if (!GlobalMemoryStatusEx(&status))
        return std::nullopt;
    return RamBytes{status.ullTotalPhys, status.ullAvailPhys};
}

std::optional<RamUsage> ramUsage(const RamBytes& ram)
{
    if (ram.usable == 0 || ram.available > ram.usable)
        return std::nullopt;

    const double inUse = static_cast<double>(ram.usable - ram.available);
    return RamUsage{100.0 * inUse / static_cast<double>(ram.usable), inUse / (1024.0 * 1024.0 * 1024.0)};
}
