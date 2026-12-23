#pragma once

#include <filesystem>
#include <string>
#include <vector>

// The result of reading the game list. All text is UTF-8.
struct GameList
{
    std::vector<std::string> names;    // Usable names, in file order.
    std::vector<std::string> warnings; // One for each bad entry that was skipped.
    std::string error;                 // Why the list can't be used. Empty if it can.
};

GameList loadGameList(const std::filesystem::path& file);
