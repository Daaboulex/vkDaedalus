#include "heroic.hpp"

#include "json_file.hpp"
#include "launch_options.hpp"
#include "launched_game.hpp"
#include "processes.hpp"

#include <algorithm>
#include <filesystem>
#include <map>
#include <set>

namespace vkBasalt
{
    namespace
    {
        namespace fs = std::filesystem;

        constexpr std::string_view wrappersKey          = "wrapperOptions";
        constexpr std::string_view programSearchingPath = "/usr/bin/env";

        struct InstalledList
        {
            std::string_view file;
            std::string_view list;
            std::string_view id;
        };

        struct HeroicStore
        {
            std::string_view           library;
            std::string_view           list;
            std::vector<InstalledList> installed;
        };

        const std::vector<HeroicStore>& heroicStores()
        {
            static const std::vector<HeroicStore> stores = {
                {"store_cache/legendary_library.json",
                 "library",
                 {{"legendaryConfig/legendary/installed.json", "", ""}, {"legendaryConfig/legendary/third-party-installed.json", "", ""}}},
                {"store_cache/gog_library.json", "games", {{"gog_store/installed.json", "installed", "appName"}}},
                {"store_cache/nile_library.json", "library", {{"nile_config/nile/installed.json", "", "id"}}},
                {"store_cache/zoom_library.json", "games", {{"zoom_store/installed.json", "installed", "appName"}}},
                {"sideload_apps/library.json", "games", {}},
            };
            return stores;
        }

        struct HeroicGame
        {
            std::string id;
            std::string name;
        };

        struct HeroicLibrary
        {
            std::vector<HeroicGame>  games;
            std::vector<std::string> problems;
        };

        struct HeroicSettings
        {
            JsonFile                   file;
            std::optional<Json>        own;
            Json                       inherited = Json::array();
            Json                       wrappers  = Json::array();
            std::string                path;
            std::string                problem;
        };

        std::string heroicFolder(const GamesEnvironment& environment)
        {
            return environment.configHome + "/heroic";
        }

        bool isAnotherGamesPart(const Json& game)
        {
            return jsonTrue(jsonAt(game, "install"), "is_dlc") || jsonTrue(game, "is_dlc");
        }

        bool isAWebPage(const Json& game)
        {
            return !jsonText(game, "browserUrl").empty();
        }

        std::map<std::string, Json> installedIn(const Json& file, const InstalledList& where)
        {
            std::map<std::string, Json> installed;
            const Json&                 list = where.list.empty() ? file : jsonAt(file, where.list);
            if (list.is_object())
                for (const auto& [id, game] : list.items())
                    installed[id] = game;
            else if (list.is_array())
                for (const Json& game : list)
                {
                    const std::string id = game.is_array() && !game.empty() && game[0].is_string() ? game[0].get<std::string>() : jsonText(game, where.id);
                    if (!id.empty())
                        installed[id] = game;
                }
            return installed;
        }

        HeroicLibrary readLibrary(const std::string& folder)
        {
            HeroicLibrary library;
            const auto    read = [&](std::string_view file) {
                JsonFile json = readJson(folder + "/" + std::string(file));
                if (!json.problem.empty())
                    library.problems.push_back(json.problem);
                return json.value;
            };
            for (const HeroicStore& store : heroicStores())
            {
                std::map<std::string, Json> known, installed;
                const Json                  owned = read(store.library);
                for (const Json& game : jsonAt(owned, store.list))
                    if (const std::string id = jsonText(game, "app_name"); !id.empty())
                    {
                        known[id] = game;
                        if (store.installed.empty() && jsonTrue(game, "is_installed"))
                            installed[id] = game;
                    }
                for (const InstalledList& where : store.installed)
                    installed.merge(installedIn(read(where.file), where));
                for (const auto& [id, game] : installed)
                {
                    const Json& entry = known.contains(id) ? known[id] : game;
                    if (isAnotherGamesPart(entry) || isAWebPage(entry) || id.find('/') != std::string::npos)
                        continue;
                    const std::string title = jsonText(entry, "title");
                    library.games.push_back({id, title.empty() ? id : title});
                }
            }
            std::sort(library.games.begin(), library.games.end(), [](const HeroicGame& a, const HeroicGame& b) { return a.name < b.name; });
            return library;
        }

        HeroicSettings readSettings(const std::string& folder, const std::string& id)
        {
            HeroicSettings settings;
            settings.path              = folder + "/GamesConfig/" + id + ".json";
            settings.file              = readJson(settings.path);
            const JsonFile    defaults = readJson(folder + "/config.json");
            settings.problem           = settings.file.problem.empty() ? defaults.problem : settings.file.problem;
            if (const Json& wrappers = jsonAt(jsonAt(defaults.value, "defaultSettings"), wrappersKey); wrappers.is_array())
                settings.inherited = wrappers;
            if (const Json& wrappers = jsonAt(jsonAt(settings.file.value, id), wrappersKey); wrappers.is_array())
                settings.own = wrappers;
            settings.wrappers = settings.own.value_or(settings.inherited);
            return settings;
        }

        bool runsVkDaedalus(const Json& wrappers)
        {
            return std::any_of(wrappers.begin(), wrappers.end(), [](const Json& wrapper) {
                return isRunCommand(jsonText(wrapper, "exe")) || wrapperRunsVkDaedalus(jsonText(wrapper, "args"));
            });
        }

        Json withVkDaedalus(Json wrappers)
        {
            if (!runsVkDaedalus(wrappers))
                wrappers.push_back({{"exe", programSearchingPath}, {"args", runCommandName}});
            return wrappers;
        }

        Json withoutVkDaedalus(const Json& wrappers)
        {
            Json kept = Json::array();
            for (Json wrapper : wrappers)
            {
                std::string program   = jsonText(wrapper, "exe");
                std::string arguments = jsonText(wrapper, "args");
                if (isRunCommand(program))
                {
                    const std::string             rest  = wrapperWithoutVkDaedalus(std::string(runCommandName) + " " + arguments);
                    const std::vector<LaunchWord> words = launchWords(rest);
                    program                             = words.empty() ? "" : words.front().text;
                    arguments                           = words.empty() ? "" : trimmedLaunch(std::string_view(rest).substr(words.front().to));
                }
                else if (wrapperRunsVkDaedalus(arguments))
                    arguments = wrapperWithoutVkDaedalus(arguments);
                else
                {
                    kept.push_back(std::move(wrapper));
                    continue;
                }
                if (program.empty() || (program == programSearchingPath && arguments.empty()))
                    continue;
                wrapper["exe"]  = program;
                wrapper["args"] = arguments;
                kept.push_back(std::move(wrapper));
            }
            return kept;
        }

        std::string shownWrappers(const Json& wrappers)
        {
            std::string shown;
            for (const Json& wrapper : wrappers)
                for (const std::string& part : {jsonText(wrapper, "exe"), jsonText(wrapper, "args")})
                    if (!part.empty())
                        shown += (shown.empty() ? "" : " ") + part;
            return shown;
        }

        std::string withWrappers(const HeroicSettings& settings, const std::string& id, const Json& wrappers)
        {
            Json file = settings.file.value;
            if (!file.is_object())
                file = Json{{id, Json::object()}, {"version", "v0"}, {"explicit", true}};
            Json&      game                 = file[id];
            const bool holdsNothingElse     = !game.is_object() || game.empty() || (game.size() == 1 && game.contains(wrappersKey));
            const bool followsTheDefaults   = holdsNothingElse && wrappers == settings.inherited;
            if (!game.is_object())
                game = Json::object();
            if (followsTheDefaults)
                game.erase(std::string(wrappersKey));
            else
                game[std::string(wrappersKey)] = wrappers;
            return file.dump(2);
        }

        Game listed(const HeroicGame& game, const Json& wrappers, bool heroicRuns)
        {
            Game entry;
            entry.key           = gameKey(heroicName, game.id);
            entry.launcher      = "Heroic";
            entry.name          = game.name;
            entry.launchOptions = shownWrappers(wrappers);
            entry.on            = runsVkDaedalus(wrappers);
            entry.launcherRuns  = heroicRuns;
            entry.recordedAs    = entry.key;
            return entry;
        }
    }

    Games heroicGames(const GamesEnvironment& environment)
    {
        Games             games;
        std::error_code   unreadable;
        const std::string flatpak = environment.home + "/.var/app/com.heroicgameslauncher.hgl";
        if (fs::is_directory(flatpak + "/config/heroic", unreadable))
            games.notes.push_back(sandboxedLauncherNote("Heroic", "Flatpak", flatpak));
        const std::string folder = heroicFolder(environment);
        if (!fs::is_directory(folder, unreadable))
            return games;
        const HeroicLibrary library = readLibrary(folder);
        games.notes.insert(games.notes.end(), library.problems.begin(), library.problems.end());
        const bool runs = electronAppRuns(folder, environment.processFolder);
        for (const HeroicGame& game : library.games)
        {
            const HeroicSettings settings = readSettings(folder, game.id);
            if (settings.problem.empty())
                games.games.push_back(listed(game, settings.wrappers, runs));
            else
                games.notes.push_back(settings.problem);
        }
        return games;
    }

    SwitchPlan planHeroicSwitches(const GamesEnvironment& environment, const std::vector<GameSwitch>& switches)
    {
        const std::string folder = heroicFolder(environment);
        std::error_code   unreadable;
        if (!fs::is_directory(folder, unreadable))
            return refusedPlan("no Heroic is installed for this user");
        if (electronAppRuns(folder, environment.processFolder))
            return refusedPlan(runningLauncherProblem("Heroic"));
        const HeroicLibrary library = readLibrary(folder);
        SwitchPlan          plan;
        for (const GameSwitch& wanted : switches)
        {
            const auto game = std::find_if(library.games.begin(), library.games.end(),
                                           [&](const HeroicGame& candidate) { return gameKey(heroicName, candidate.id) == wanted.key; });
            if (game == library.games.end())
                return refusedPlan("there is no game " + wanted.key);
            const HeroicSettings settings = readSettings(folder, game->id);
            if (!settings.problem.empty())
                return refusedPlan(settings.problem);
            const Json        wrappers = wanted.on ? withVkDaedalus(settings.wrappers) : withoutVkDaedalus(settings.wrappers);
            const std::string before   = settings.file.text.value_or("");
            const std::string after    = wrappers == settings.wrappers ? before : withWrappers(settings, game->id, wrappers);
            plan.changes.push_back({settings.path, settings.file.text, after, "Heroic's file", {listed(*game, wrappers, false)}});
        }
        return plan;
    }
}
