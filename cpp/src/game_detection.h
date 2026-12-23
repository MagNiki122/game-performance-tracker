#pragma once

#include <chrono>
#include <functional>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

// The .exe names of the programs that are running, or nothing if Windows couldn't provide them.
using ProgramNames = std::optional<std::vector<std::string>>;

// Asks Windows which programs are running. It reads only the list Windows keeps, and never
// opens a program itself, because anti-cheat software could object to that.
ProgramNames listRunningPrograms();

// Waits until one of the games is running and returns its name as Windows reports it. If several
// are running, the one highest in the list wins. Tests can pass their own list of programs.
std::string waitForGame(const std::vector<std::string>& games, const std::function<ProgramNames()>& listPrograms,
                        std::chrono::milliseconds pause, std::ostream& err);
