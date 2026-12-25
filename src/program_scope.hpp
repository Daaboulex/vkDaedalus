#pragma once

#include <string>

namespace vkBasalt
{
    struct RunningProgram
    {
        std::string name;
        std::string gameFolder;
        bool        ofWineItself   = false;
        bool        choseAProfile  = false;
    };

    struct NamedGame
    {
        std::string program;
        std::string commandProgram;
        std::string gameFolder;
    };

    bool partOfTheGame(const RunningProgram& running, const NamedGame& named);
    bool programBypassed();
    bool leftOutOfTheGame();
}
