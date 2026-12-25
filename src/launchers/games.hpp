#ifndef GAMES_HPP_INCLUDED
#define GAMES_HPP_INCLUDED

#include <string>
#include <vector>

namespace vkBasalt
{
    struct GamesEnvironment
    {
        std::string home;
        std::string dataHome;
        std::string searchPath;
        std::string processFolder = "/proc";
    };

    struct Game
    {
        std::string key;
        std::string launcher;
        std::string name;
        bool        on = false;
        std::string launchOptions;
        bool        launcherRuns = false;
    };

    struct Games
    {
        std::vector<Game>        games;
        std::vector<std::string> notes;
    };

    struct GameSwitch
    {
        std::string key;
        bool        on = false;
    };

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
