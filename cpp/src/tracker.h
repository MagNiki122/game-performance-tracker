#pragma once

#include "game_detection.h"

#include <filesystem>
#include <functional>
#include <iosfwd>
#include <string_view>

// Always the first line the program prints.
inline constexpr std::string_view titleLine = "Game Performance Tracker\n";

// Runs the tracker with the given game list and returns the program's exit code.
// Results go to out; warnings and errors go to err. Tests can pass their own list of programs.
int runTracker(const std::filesystem::path& gameListFile, std::ostream& out, std::ostream& err,
               const std::function<ProgramNames()>& listPrograms = listRunningPrograms);
