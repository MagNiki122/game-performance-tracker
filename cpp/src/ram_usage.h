#pragma once

#include <cstdint>
#include <optional>

// The whole PC's RAM at one moment, in bytes.
struct RamBytes
{
    std::uint64_t usable;    // All the RAM Windows can use. Can be slightly less than what is installed.
    std::uint64_t available; // Includes RAM that Windows only uses to cache files.
};

struct RamUsage
{
    double percent; // From 0 to 100.
    double gb;      // The amount in use. 1 GB is 1024 * 1024 * 1024 bytes.
};

// Asks Windows for the RAM now, or returns nothing if Windows couldn't provide it.
std::optional<RamBytes> readRam();

// How much RAM is in use, or nothing if the numbers make no sense.
std::optional<RamUsage> ramUsage(const RamBytes& ram);
