#include "faugus.hpp"

#include "json_file.hpp"
#include "launch_options.hpp"
#include "launched_game.hpp"
#include "processes.hpp"

#include <algorithm>
#include <filesystem>

namespace vkBasalt
{
    namespace
    {
        namespace fs = std::filesystem;

        constexpr std::string_view faugusLauncher   = "Faugus Launcher";
        constexpr std::string_view argumentsKey     = "launch_arguments";
        constexpr char             betweenArguments = '\n';

        std::string gamesFile(const GamesEnvironment& environment)
        {
            return environment.dataHome + "/faugus-launcher/games.json";
        }

        bool faugusRuns(const GamesEnvironment& environment)
        {
            return aProcessHasArgument(environment.processFolder, {"faugus.launcher", "faugus.tray_only"});
        }

        bool isListed(const Json& game)
        {
            return !jsonText(game, "gameid").empty() && jsonText(game, "runner") != "Steam";
        }

        Game listed(const Json& game, bool launcherRuns)
        {
            const std::string id        = jsonText(game, "gameid");
            const std::string title     = jsonText(game, "title");
            const std::string arguments = jsonText(game, argumentsKey);
            Game              entry;
            entry.key           = gameKey(faugusName, id);
            entry.launcher      = faugusLauncher;
            entry.name          = title.empty() ? id : title;
            entry.launchOptions = arguments;
            entry.on            = wrapperRunsVkDaedalus(arguments);
            entry.launcherRuns  = launcherRuns;
            entry.recordedAs    = entry.key;
            return entry;
        }
    }

    Games faugusGames(const GamesEnvironment& environment)
    {
        Games             games;
        std::error_code   unreadable;
        const std::string flatpak = environment.home + "/.var/app/io.github.Faugus.faugus-launcher";
        if (fs::exists(flatpak + "/data/faugus-launcher/games.json", unreadable))
            games.notes.push_back(sandboxedLauncherNote(std::string(faugusLauncher), "Flatpak", flatpak));
        const JsonFile file = readJson(gamesFile(environment));
        if (!file.problem.empty())
            games.notes.push_back(file.problem);
        if (!file.value.is_array())
            return games;
        const bool runs = faugusRuns(environment);
        for (const Json& game : file.value)
            if (isListed(game))
                games.games.push_back(listed(game, runs));
        std::sort(games.games.begin(), games.games.end(), [](const Game& a, const Game& b) { return a.name < b.name; });
        return games;
    }

    SwitchPlan planFaugusSwitches(const GamesEnvironment& environment, const std::vector<GameSwitch>& switches)
    {
        const std::string path = gamesFile(environment);
        JsonFile          file = readJson(path);
        if (!file.problem.empty())
            return refusedPlan(file.problem);
        if (!file.value.is_array())
            return refusedPlan("no Faugus Launcher is installed for this user");
        if (faugusRuns(environment))
            return refusedPlan(runningLauncherProblem(std::string(faugusLauncher)));
        const Json        before = file.value;
        std::vector<Game> changed;
        for (const GameSwitch& wanted : switches)
        {
            const auto game = std::find_if(file.value.begin(), file.value.end(), [&](const Json& candidate) {
                return isListed(candidate) && gameKey(faugusName, jsonText(candidate, "gameid")) == wanted.key;
            });
            if (game == file.value.end())
                return refusedPlan("there is no game " + wanted.key);
            const std::string arguments = jsonText(*game, argumentsKey);
            const std::string after     = wanted.on ? wrapperWithVkDaedalus(arguments, betweenArguments) : wrapperWithoutVkDaedalus(arguments);
            if (wanted.on && !wrapperRunsVkDaedalus(after))
                return refusedPlan(openQuoteProblem(listed(*game, false).name, std::string(faugusLauncher)));
            if (after != arguments)
                (*game)[std::string(argumentsKey)] = after;
            changed.push_back(listed(*game, false));
        }
        SwitchPlan plan;
        plan.changes.push_back({path, file.text, file.value == before ? *file.text : file.value.dump(4), "Faugus Launcher's file", std::move(changed)});
        return plan;
    }
}
