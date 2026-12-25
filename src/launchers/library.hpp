#ifndef LIBRARY_HPP_INCLUDED
#define LIBRARY_HPP_INCLUDED

#include "launchers/games.hpp"
#include "run_record.hpp"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace vkBasalt
{
    struct LibraryProgram
    {
        std::string                 name;
        std::optional<WindowSystem> window;
        std::string                 profile;
        bool                        leftOut = false;

        bool operator==(const LibraryProgram&) const = default;
    };

    struct LibraryRow
    {
        std::optional<Game>         game;
        std::vector<LibraryProgram> programs;

        bool operator==(const LibraryRow&) const = default;
    };

    std::map<std::string, std::string> profileOfEachProgram(const std::map<std::string, std::vector<std::string>>& programsOfEachProfile);

    std::vector<LibraryRow> libraryRows(const std::vector<Game>&                  games,
                                        const std::vector<RunRecord>&             records,
                                        const std::map<std::string, std::string>& profileOfProgram,
                                        const std::string&                        profileOfAnUnsetProgram,
                                        const std::string&                        profileOfALeftOutProgram);
}

#endif
