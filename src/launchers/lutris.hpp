#ifndef LUTRIS_HPP_INCLUDED
#define LUTRIS_HPP_INCLUDED

#include "launcher.hpp"

#include <vector>

namespace vkBasalt
{
    Games      lutrisGames(const GamesEnvironment& environment);
    SwitchPlan planLutrisSwitches(const GamesEnvironment& environment, const std::vector<GameSwitch>& switches);
}

#endif
