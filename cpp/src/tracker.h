#pragma once

#include <filesystem>
#include <iosfwd>
#include <string_view>

// Always the first line the program prints.
inline constexpr std::string_view titleLine = "Game Performance Tracker\n";

// Runs the tracker with the given game list and returns the program's exit code.
// Results go to out; warnings and errors go to err.
int runTracker(const std::filesystem::path& gameListFile, std::ostream& out, std::ostream& err);
