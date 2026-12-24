#pragma once

#include "clocks.h"
#include "cpu_usage.h"
#include "game_detection.h"
#include "ram_usage.h"

#include <chrono>
#include <functional>
#include <optional>
#include <thread>

// Everything the tracker needs from Windows while it runs. The program uses these defaults.
// Tests replace them, so that hours can pass in an instant and readings can fail on demand.
struct Platform
{
    std::function<ProgramNames()> listPrograms = ::listRunningPrograms;
    std::function<std::optional<CpuTimes>()> readCpuTimes = ::readCpuTimes;
    std::function<std::optional<RamBytes>()> readRam = ::readRam;
    std::function<Clocks()> readClocks = ::readClocks;
    std::function<void(std::chrono::nanoseconds)> wait = [](std::chrono::nanoseconds time) { std::this_thread::sleep_for(time); };
};
