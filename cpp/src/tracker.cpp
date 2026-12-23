#include "tracker.h"

#include "game_list.h"

#include <chrono>
#include <filesystem>
#include <functional>
#include <ostream>
#include <string>

int runTracker(const std::filesystem::path& gameListFile, std::ostream& out, std::ostream& err,
               const std::function<ProgramNames()>& listPrograms)
{
    // Flushed so that it appears before any warnings, which go to a different output.
    out << titleLine << std::flush;

    const GameList list = loadGameList(gameListFile);
    for (const std::string& warning : list.warnings)
        err << "Warning: " << warning << '\n';

    if (!list.error.empty())
    {
        err << "Error: " << list.error << '\n';
        return 1;
    }

    out << "Games in list: " << list.names.size() << '\n';
    for (const std::string& name : list.names)
        out << name << '\n';

    // Flushed so that the text appears before the wait, even when it goes to a file.
    out << "Waiting For Game...\n" << std::flush;
    const std::string game = waitForGame(list.names, listPrograms, std::chrono::seconds(3), err);
    out << "Game Detected: " << game << '\n';
    return 0;
}
