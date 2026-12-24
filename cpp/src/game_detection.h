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

// Checks which games are running, again and again, and reports when one is found, when it has
// closed, and when a game higher in the list takes over. It never returns: Ctrl+C ends the program.
// Tests pass their own list of programs, and end the loop by throwing an exception from it.
[[noreturn]] void watchGames(const std::vector<std::string>& games, const std::function<ProgramNames()>& listPrograms,
                             std::chrono::milliseconds pause, std::ostream& out, std::ostream& err);
