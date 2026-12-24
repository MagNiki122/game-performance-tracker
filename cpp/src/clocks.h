#pragma once

#include <chrono>
#include <string>

// The same moment on three clocks, because each one answers a different question.
struct Clocks
{
    std::chrono::steady_clock::time_point steady; // Never jumps, and keeps counting while the PC sleeps.
    std::chrono::nanoseconds awake;               // Never jumps, but stops while the PC sleeps.
    std::chrono::system_clock::time_point wall;   // The date and time, which the user or Windows can change.
};

Clocks readClocks();

// The time of day in the PC's time zone, such as 21:15:03.
std::string localTimeText(std::chrono::system_clock::time_point time);
