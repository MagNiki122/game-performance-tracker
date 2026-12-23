#include "tracker.h"

#include "game_list.h"

#include <ostream>

int runTracker(const std::filesystem::path& gameListFile, std::ostream& out, std::ostream& err)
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
    return 0;
}
