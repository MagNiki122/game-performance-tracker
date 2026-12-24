#pragma once

#include "game_detection.h"

#include <filesystem>
#include <functional>
#include <iosfwd>
#include <string_view>

// Always the first line the program prints.
inline constexpr std::string_view titleLine = "Game Performance Tracker\n";

// Runs the tracker with the given game list. It returns an exit code only if the list can't be
// used. Otherwise it watches for games until Ctrl+C ends the program.
// Results go to out; warnings and errors go to err. Tests can pass their own list of programs.
int runTracker(const std::filesystem::path& gameListFile, std::ostream& out, std::ostream& err,
               const std::function<ProgramNames()>& listPrograms = listRunningPrograms);
