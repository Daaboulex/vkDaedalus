#include "launchers/games.hpp"

#include <iostream>
#include <string>
#include <vector>

using namespace vkBasalt;

namespace
{
    void print(const Game& game)
    {
        std::cout << game.key << "\t" << (game.on ? "on" : "off") << "\t" << game.name << "\n";
    }

    int usage()
    {
        std::cerr << "usage: vkdaedalus-games [on|off <game>...]\n"
                     "without arguments, lists the games of the launchers it finds, one a line: the game's key, on or off, its name;\n"
                     "on makes the launcher start the game with vkdaedalus-run and off takes that out again, both keeping every\n"
                     "other launch option of the game; a game is named by its key, such as steam:220 or lutris:3\n";
        return 2;
    }
}

int main(int argc, char** argv)
{
    const GamesEnvironment environment = gamesEnvironmentOfProcess();
    if (argc == 1)
    {
        const Games games = readGames(environment);
        for (const std::string& note : games.notes)
            std::cerr << "vkdaedalus-games: " << note << "\n";
        for (const Game& game : games.games)
            print(game);
        return 0;
    }
    const std::string verb = argv[1];
    if ((verb != "on" && verb != "off") || argc < 3)
        return usage();
    std::vector<GameSwitch> switches;
    for (int index = 2; index < argc; index++)
        switches.push_back({argv[index], verb == "on"});
    const GameSwitchResult result = switchGames(environment, switches);
    if (!result.problem.empty())
    {
        std::cerr << "vkdaedalus-games: " << result.problem << "\n";
        return 1;
    }
    for (const Game& game : result.changed)
        print(game);
    return 0;
}
