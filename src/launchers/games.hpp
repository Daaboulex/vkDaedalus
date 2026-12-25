#ifndef GAMES_HPP_INCLUDED
#define GAMES_HPP_INCLUDED

#include "launcher.hpp"

#include <string>
#include <vector>

namespace vkBasalt
{
    struct GameSwitchResult
    {
        std::vector<Game> changed;
        std::string       problem;
    };

    GamesEnvironment gamesEnvironmentOfProcess();
    bool             runCommandIsOnPath(const GamesEnvironment& environment);
    Games            readGames(const GamesEnvironment& environment);
    GameSwitchResult switchGames(const GamesEnvironment& environment, const std::vector<GameSwitch>& switches);
}

#endif
