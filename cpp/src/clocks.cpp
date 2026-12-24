#include "clocks.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <realtimeapiset.h>

#include <chrono>
#include <cstdint>
#include <format>
#include <ratio>
#include <string>

namespace
{

// Windows counts time in units of 100 nanoseconds.
using WindowsTicks = std::chrono::duration<std::int64_t, std::ratio<1, 10'000'000>>;

} // namespace

Clocks readClocks()
{
    Clocks clocks{};
    clocks.steady = std::chrono::steady_clock::now();
    clocks.wall = std::chrono::system_clock::now();

    ULONGLONG awake = 0; // Can only fail if the pointer is null.
    QueryUnbiasedInterruptTime(&awake);
    clocks.awake = WindowsTicks(static_cast<std::int64_t>(awake));
    return clocks;
}

std::string localTimeText(std::chrono::system_clock::time_point time)
{
    // A FILETIME counts from 1601, but system_clock counts from 1970. This is the difference.
    constexpr WindowsTicks from1601To1970(116'444'736'000'000'000);
    const WindowsTicks ticks = std::chrono::floor<WindowsTicks>(time.time_since_epoch()) + from1601To1970;

    ULARGE_INTEGER parts{};
    parts.QuadPart = static_cast<ULONGLONG>(ticks.count());
    const FILETIME fileTime{parts.LowPart, parts.HighPart};

    // These use the time zone set now, even if it changed after the tracker started.
    SYSTEMTIME utc{};
    SYSTEMTIME local{};
    if (!FileTimeToSystemTime(&fileTime, &utc) || !SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local))
        return "??:??:??";
    return std::format("{:02}:{:02}:{:02}", local.wHour, local.wMinute, local.wSecond);
}
