#ifndef STEAM_HPP_INCLUDED
#define STEAM_HPP_INCLUDED

#include "launcher.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace vkBasalt
{
    inline constexpr std::string_view steamRedistributablesAppId = "228980";

    struct SteamPlace
    {
        std::string root;
        std::string pidFile;
        std::string sandbox;
    };

    struct SteamApp
    {
        std::string id;
        std::string name;
        std::string folder;
        bool        tool = false;
    };

    struct SteamAccount
    {
        std::string id;
        std::string localConfig;
    };

    struct Steam
    {
        SteamPlace                  place;
        std::vector<SteamApp>       apps;
        std::optional<SteamAccount> account;
        std::string                 accountProblem;
        std::vector<std::string>    problems;
    };

    struct SteamOptions
    {
        std::optional<std::string> options;
        std::string                problem;
    };

    std::vector<SteamPlace>    steamPlaces(const std::string& home, const std::string& dataHome);
    Steam                      readSteam(const SteamPlace& place);
    bool                       steamRuns(const SteamPlace& place, const std::string& processFolder = "/proc");
    std::string                steamAccountFolderOf(std::string_view steamId64);
    SteamOptions               steamLaunchOptionsIn(std::string_view localConfig, std::string_view appId);
    std::optional<std::string> withSteamLaunchOptions(
        std::string_view localConfig, std::string_view appId, std::string_view options, std::string& problem);

    Games      steamGames(const GamesEnvironment& environment);
    SwitchPlan planSteamSwitches(const GamesEnvironment& environment, const std::vector<GameSwitch>& switches);
}

#endif
