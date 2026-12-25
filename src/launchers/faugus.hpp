#ifndef FAUGUS_HPP_INCLUDED
#define FAUGUS_HPP_INCLUDED

#include "launcher.hpp"

#include <vector>

namespace vkBasalt
{
    Games      faugusGames(const GamesEnvironment& environment);
    SwitchPlan planFaugusSwitches(const GamesEnvironment& environment, const std::vector<GameSwitch>& switches);
}

#endif
