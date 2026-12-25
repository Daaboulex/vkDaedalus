#include "lutris.hpp"

#include "../file_text.hpp"
#include "launch_options.hpp"
#include "launched_game.hpp"
#include "yaml_text.hpp"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <optional>
#include <sqlite3.h>

namespace vkBasalt
{
    namespace
    {
        namespace fs = std::filesystem;

        constexpr std::string_view systemSection = "system";
        constexpr std::string_view commandPrefix = "prefix_command";

        struct LutrisPlace
        {
            std::string settings;
            std::string database;
        };

        struct LutrisGame
        {
            std::string id;
            std::string name;
            std::string runner;
            std::string file;
        };

        struct LutrisLibrary
        {
            std::vector<LutrisGame> games;
            std::string             problem;
        };

        struct LutrisPrefix
        {
            std::string                text;
            std::optional<std::string> own;
            std::string                inherited;
            std::string                command;
            std::string                problem;
        };

        std::optional<LutrisPlace> lutrisPlace(const GamesEnvironment& environment)
        {
            std::error_code   unreadable;
            const std::string own  = environment.configHome + "/lutris";
            const std::string data = environment.dataHome + "/lutris";
            const LutrisPlace place{fs::is_directory(own, unreadable) ? own : data, data + "/pga.db"};
            if (!fs::exists(place.database, unreadable))
                return std::nullopt;
            return place;
        }

        bool startsItsGameThroughAnotherProgram(std::string_view runner)
        {
            return runner == "steam" || runner == "flatpak";
        }

        LutrisLibrary readLibrary(const LutrisPlace& place)
        {
            LutrisLibrary library;
            sqlite3*      opened = nullptr;
            const int     status = sqlite3_open_v2(place.database.c_str(), &opened, SQLITE_OPEN_READONLY, nullptr);
            const std::unique_ptr<sqlite3, int (*)(sqlite3*)> database(opened, sqlite3_close);
            const auto                                        problem = [&] { return place.database + ": " + sqlite3_errmsg(database.get()); };
            if (status != SQLITE_OK)
            {
                library.problem = problem();
                return library;
            }
            sqlite3_busy_timeout(database.get(), 1000);
            sqlite3_stmt* prepared = nullptr;
            constexpr const char* installedGames =
                "SELECT id, name, runner, configpath FROM games WHERE installed = 1 AND configpath <> '' ORDER BY name COLLATE NOCASE, id";
            if (sqlite3_prepare_v2(database.get(), installedGames, -1, &prepared, nullptr) != SQLITE_OK)
            {
                library.problem = problem();
                return library;
            }
            const std::unique_ptr<sqlite3_stmt, int (*)(sqlite3_stmt*)> row(prepared, sqlite3_finalize);
            const auto                                                  column = [&](int index) {
                const unsigned char* text = sqlite3_column_text(row.get(), index);
                return std::string(text ? reinterpret_cast<const char*>(text) : "");
            };
            int step = SQLITE_ROW;
            while ((step = sqlite3_step(row.get())) == SQLITE_ROW)
            {
                LutrisGame game{column(0), column(1), column(2), place.settings + "/games/" + column(3) + ".yml"};
                if (!startsItsGameThroughAnotherProgram(game.runner))
                    library.games.push_back(std::move(game));
            }
            if (step != SQLITE_DONE)
                library.problem = problem();
            return library;
        }

        YamlText prefixOf(const std::string& file, std::string* text = nullptr)
        {
            YamlText       prefix;
            const FileText read = readFileText(file);
            if (!read.problem.empty())
                prefix.problem = read.problem;
            else if (read.exists)
                prefix = yamlTextIn(read.text, systemSection, commandPrefix);
            if (read.problem.empty() && !prefix.problem.empty())
                prefix.problem = file + ", " + prefix.problem;
            if (text)
                *text = read.text;
            return prefix;
        }

        LutrisPrefix readPrefix(const LutrisPlace& place, const LutrisGame& game)
        {
            LutrisPrefix   prefix;
            const YamlText own    = prefixOf(game.file, &prefix.text);
            const YamlText runner = prefixOf(place.settings + "/runners/" + game.runner + ".yml");
            const YamlText system = prefixOf(place.settings + "/system.yml");
            for (const YamlText* read : {&own, &runner, &system})
                if (!read->problem.empty())
                {
                    prefix.problem = read->problem;
                    return prefix;
                }
            prefix.own       = own.value;
            prefix.inherited = runner.value.value_or(system.value.value_or(""));
            prefix.command   = own.value.value_or(prefix.inherited);
            return prefix;
        }

        Game listed(const LutrisGame& game, const std::string& prefix)
        {
            Game entry;
            entry.key           = gameKey(lutrisName, game.id);
            entry.launcher      = "Lutris";
            entry.name          = game.name.empty() ? "game " + game.id : game.name;
            entry.launchOptions = prefix;
            entry.on            = wrapperRunsVkDaedalus(prefix);
            entry.recordedAs    = gameKey(lutrisName, game.name);
            return entry;
        }
    }

    Games lutrisGames(const GamesEnvironment& environment)
    {
        Games             games;
        std::error_code   unreadable;
        const std::string flatpak = environment.home + "/.var/app/net.lutris.Lutris";
        if (fs::exists(flatpak + "/data/lutris/pga.db", unreadable))
            games.notes.push_back(sandboxedLauncherNote("Lutris", "Flatpak", flatpak));
        const std::optional<LutrisPlace> place = lutrisPlace(environment);
        if (!place)
            return games;
        const LutrisLibrary library = readLibrary(*place);
        if (!library.problem.empty())
            games.notes.push_back(library.problem);
        for (const LutrisGame& game : library.games)
        {
            const LutrisPrefix prefix = readPrefix(*place, game);
            if (prefix.problem.empty())
                games.games.push_back(listed(game, prefix.command));
            else
                games.notes.push_back(prefix.problem);
        }
        return games;
    }

    SwitchPlan planLutrisSwitches(const GamesEnvironment& environment, const std::vector<GameSwitch>& switches)
    {
        const std::optional<LutrisPlace> place = lutrisPlace(environment);
        if (!place)
            return refusedPlan("no Lutris is installed for this user");
        const LutrisLibrary library = readLibrary(*place);
        if (!library.problem.empty())
            return refusedPlan(library.problem);
        SwitchPlan plan;
        for (const GameSwitch& wanted : switches)
        {
            const auto game = std::find_if(library.games.begin(), library.games.end(),
                                           [&](const LutrisGame& candidate) { return gameKey(lutrisName, candidate.id) == wanted.key; });
            if (game == library.games.end())
                return refusedPlan("there is no game " + wanted.key);
            const LutrisPrefix prefix = readPrefix(*place, *game);
            if (!prefix.problem.empty())
                return refusedPlan(prefix.problem);
            const std::string command = wanted.on ? wrapperWithVkDaedalus(prefix.command) : wrapperWithoutVkDaedalus(prefix.command);
            if (wanted.on && !wrapperRunsVkDaedalus(command))
                return refusedPlan(openQuoteProblem(game->name, "Lutris"));
            std::string after = prefix.text;
            if (command != prefix.command)
            {
                std::string                      problem;
                const std::optional<std::string> own     = command == prefix.inherited ? std::nullopt : std::optional(command);
                const std::optional<std::string> changed = withYamlText(prefix.text, systemSection, commandPrefix, own, problem);
                if (!changed)
                    return refusedPlan(game->file + ", " + problem + "; set its command prefix in Lutris");
                after = *changed;
            }
            plan.changes.push_back({game->file, prefix.text, after, "Lutris's file", {listed(*game, command)}});
        }
        return plan;
    }
}
