#ifndef HEROIC_HPP_INCLUDED
#define HEROIC_HPP_INCLUDED

#include "launcher.hpp"

#include <vector>

namespace vkBasalt
{
    Games      heroicGames(const GamesEnvironment& environment);
    SwitchPlan planHeroicSwitches(const GamesEnvironment& environment, const std::vector<GameSwitch>& switches);
}

#endif
