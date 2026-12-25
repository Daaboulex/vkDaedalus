#include "games.hpp"

#include "../file_text.hpp"
#include "faugus.hpp"
#include "heroic.hpp"
#include "launch_options.hpp"
#include "launched_game.hpp"
#include "lutris.hpp"
#include "steam.hpp"

#include <algorithm>
#include <cstdlib>
#include <sstream>
#include <unistd.h>

namespace vkBasalt
{
    namespace
    {
        struct Launcher
        {
            std::string_view name;
            Games (*games)(const GamesEnvironment&);
            SwitchPlan (*plan)(const GamesEnvironment&, const std::vector<GameSwitch>&);
        };

        constexpr Launcher launchers[] = {
            {steamName, steamGames, planSteamSwitches},
            {lutrisName, lutrisGames, planLutrisSwitches},
            {heroicName, heroicGames, planHeroicSwitches},
            {faugusName, faugusGames, planFaugusSwitches},
        };

        std::string environmentValue(const char* name)
        {
            const char* value = std::getenv(name);
            return value ? value : "";
        }

        std::string environmentFolder(const char* name, const std::string& otherwise)
        {
            const std::string folder = environmentValue(name);
            return folder.empty() ? otherwise : folder;
        }

        bool isOf(const Launcher& launcher, const GameSwitch& wanted)
        {
            return wanted.key.starts_with(std::string(launcher.name) + ":");
        }

        bool write(const PlannedChange& change, std::string& problem)
        {
            if (change.after == change.before.value_or(""))
                return true;
            WriteRules rules;
            rules.refuseReadOnly = true;
            rules.writer         = "vkDaedalus";
            if (change.before
                && !replaceFileAtomically(change.path + ".before-vkdaedalus", *change.before, "the copy of " + change.whoseFile, rules, problem))
                return false;
            return replaceFileAtomically(change.path, change.after, change.whoseFile, rules, problem);
        }
    }

    GamesEnvironment gamesEnvironmentOfProcess()
    {
        GamesEnvironment environment;
        environment.home       = environmentValue("HOME");
        environment.dataHome   = environmentFolder("XDG_DATA_HOME", environment.home + "/.local/share");
        environment.configHome = environmentFolder("XDG_CONFIG_HOME", environment.home + "/.config");
        environment.searchPath = environmentValue("PATH");
        return environment;
    }

    bool runCommandIsOnPath(const GamesEnvironment& environment)
    {
        std::stringstream folders(environment.searchPath);
        std::string       folder;
        while (std::getline(folders, folder, ':'))
            if (!folder.empty() && access((folder + "/" + std::string(runCommandName)).c_str(), X_OK) == 0)
                return true;
        return false;
    }

    Games readGames(const GamesEnvironment& environment)
    {
        Games all;
        for (const Launcher& launcher : launchers)
        {
            Games games = launcher.games(environment);
            std::move(games.games.begin(), games.games.end(), std::back_inserter(all.games));
            std::move(games.notes.begin(), games.notes.end(), std::back_inserter(all.notes));
        }
        return all;
    }

    GameSwitchResult switchGames(const GamesEnvironment& environment, const std::vector<GameSwitch>& switches)
    {
        GameSwitchResult result;
        const bool       turnsOn = std::any_of(switches.begin(), switches.end(), [](const GameSwitch& s) { return s.on; });
        if (turnsOn && !runCommandIsOnPath(environment))
        {
            result.problem = std::string(runCommandName) + " is in none of the folders of PATH, so a game told to start with it would not start";
            return result;
        }
        for (const GameSwitch& wanted : switches)
            if (std::none_of(std::begin(launchers), std::end(launchers), [&](const Launcher& launcher) { return isOf(launcher, wanted); }))
            {
                result.problem = "there is no game " + wanted.key;
                return result;
            }
        std::vector<PlannedChange> changes;
        for (const Launcher& launcher : launchers)
        {
            std::vector<GameSwitch> own;
            std::copy_if(switches.begin(), switches.end(), std::back_inserter(own), [&](const GameSwitch& wanted) { return isOf(launcher, wanted); });
            if (own.empty())
                continue;
            SwitchPlan plan = launcher.plan(environment, own);
            if (!plan.problem.empty())
            {
                result.problem = plan.problem;
                return result;
            }
            std::move(plan.changes.begin(), plan.changes.end(), std::back_inserter(changes));
        }
        for (PlannedChange& change : changes)
        {
            if (!write(change, result.problem))
                return result;
            std::move(change.games.begin(), change.games.end(), std::back_inserter(result.changed));
        }
        return result;
    }
}
