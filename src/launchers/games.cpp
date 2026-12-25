#include "games.hpp"

#include "../file_text.hpp"
#include "launch_options.hpp"
#include "steam.hpp"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <sstream>
#include <unistd.h>

namespace vkBasalt
{
    namespace
    {
        constexpr std::string_view steamKeyStart = "steam:";

        std::string environmentValue(const char* name)
        {
            const char* value = std::getenv(name);
            return value ? value : "";
        }

        std::optional<SteamPlace> systemSteam(const GamesEnvironment& environment, std::vector<std::string>* notes)
        {
            std::optional<SteamPlace> system;
            for (const SteamPlace& place : steamPlaces(environment.home, environment.dataHome))
            {
                if (place.sandbox.empty())
                {
                    if (!system)
                        system = place;
                }
                else if (notes)
                    notes->push_back("Steam is installed as a " + place.sandbox + " at " + place.root
                                     + ". Its games are not listed: inside that sandbox a game starts without the system's vkdaedalus-run.");
            }
            return system;
        }

        Game gameOf(const SteamApp& app, const std::string& options)
        {
            Game game;
            game.key           = std::string(steamKeyStart) + app.id;
            game.launcher      = "Steam";
            game.name          = app.name.empty() ? "app " + app.id : app.name;
            game.launchOptions = options;
            game.on            = launchRunsVkDaedalus(options);
            return game;
        }
    }

    GamesEnvironment gamesEnvironmentOfProcess()
    {
        GamesEnvironment environment;
        environment.home       = environmentValue("HOME");
        environment.dataHome   = environmentValue("XDG_DATA_HOME");
        environment.searchPath = environmentValue("PATH");
        if (environment.dataHome.empty())
            environment.dataHome = environment.home + "/.local/share";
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
        Games                           games;
        const std::optional<SteamPlace> place = systemSteam(environment, &games.notes);
        if (!place)
            return games;
        const Steam steam = readSteam(*place);
        for (const std::string& problem : steam.problems)
            games.notes.push_back(problem);
        if (!steam.account)
        {
            games.notes.push_back(steam.accountProblem + ", so no game of it can be listed with its launch options.");
            return games;
        }
        const FileText file = readFileText(steam.account->localConfig);
        if (!file.exists || !file.problem.empty())
        {
            games.notes.push_back(file.problem.empty() ? steam.account->localConfig + " does not exist" : file.problem);
            return games;
        }
        const bool runs = steamRuns(*place, environment.processFolder);
        for (const SteamApp& app : steam.apps)
        {
            if (app.tool)
                continue;
            const SteamOptions options = steamLaunchOptionsIn(file.text, app.id);
            if (!options.options)
            {
                games.notes.push_back(steam.account->localConfig + ": " + options.problem);
                return games;
            }
            games.games.push_back(gameOf(app, *options.options));
            games.games.back().launcherRuns = runs;
        }
        return games;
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
        const std::optional<SteamPlace> place = systemSteam(environment, nullptr);
        if (!place)
        {
            result.problem = "no Steam is installed for this user";
            return result;
        }
        const Steam steam = readSteam(*place);
        if (!steam.account)
        {
            result.problem = steam.accountProblem;
            return result;
        }
        if (steamRuns(*place, environment.processFolder))
        {
            result.problem = "Steam is running: it reads no change made to its file and writes its own launch options over it; close Steam first";
            return result;
        }
        const FileText file = readFileText(steam.account->localConfig);
        if (!file.exists || !file.problem.empty())
        {
            result.problem = file.problem.empty() ? steam.account->localConfig + " does not exist" : file.problem;
            return result;
        }
        std::string       text = file.text;
        std::vector<Game> changed;
        for (const GameSwitch& wanted : switches)
        {
            const auto app = std::find_if(steam.apps.begin(), steam.apps.end(), [&](const SteamApp& candidate) {
                return !candidate.tool && std::string(steamKeyStart) + candidate.id == wanted.key;
            });
            if (app == steam.apps.end())
            {
                result.problem = "there is no game " + wanted.key;
                return result;
            }
            const SteamOptions before = steamLaunchOptionsIn(text, app->id);
            if (!before.options)
            {
                result.problem = steam.account->localConfig + ": " + before.problem;
                return result;
            }
            const std::string after = wanted.on ? launchWithVkDaedalus(*before.options) : launchWithoutVkDaedalus(*before.options);
            std::string       problem;
            const std::optional<std::string> edited = withSteamLaunchOptions(text, app->id, after, problem);
            if (!edited)
            {
                result.problem = steam.account->localConfig + ": " + problem;
                return result;
            }
            text = *edited;
            changed.push_back(gameOf(*app, after));
        }
        if (text == file.text)
        {
            result.changed = std::move(changed);
            return result;
        }
        WriteRules rules;
        rules.refuseReadOnly = true;
        rules.writer         = "vkDaedalus";
        std::string problem;
        if (!replaceFileAtomically(steam.account->localConfig + ".before-vkdaedalus", file.text, "the copy of Steam's file", rules, problem)
            || !replaceFileAtomically(steam.account->localConfig, text, "Steam's file", rules, problem))
        {
            result.problem = problem;
            return result;
        }
        result.changed = std::move(changed);
        return result;
    }
}
