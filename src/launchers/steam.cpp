#include "steam.hpp"

#include "../file_text.hpp"
#include "launch_options.hpp"
#include "launched_game.hpp"
#include "vdf.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>

namespace vkBasalt
{
    namespace
    {
        namespace fs = std::filesystem;

        constexpr uint64_t steamId64Base = 76561197960265728ull;

        struct KnownPlace
        {
            std::string_view root;
            std::string_view pidFile;
            std::string_view sandbox;
        };

        constexpr KnownPlace placesUnderHome[] = {
            {".steam/steam", ".steam/steam.pid", ""},
            {".var/app/com.valvesoftware.Steam/.local/share/Steam", ".var/app/com.valvesoftware.Steam/.steam/steam.pid", "Flatpak"},
            {"snap/steam/common/.local/share/Steam", "snap/steam/common/.steam/steam.pid", "Snap"},
        };

        std::optional<VdfNode> parsedFile(const std::string& path, std::string& problem)
        {
            const FileText file = readFileText(path);
            if (!file.problem.empty())
            {
                problem = file.problem;
                return std::nullopt;
            }
            if (!file.exists)
            {
                problem = path + " does not exist";
                return std::nullopt;
            }
            VdfDocument document = parseVdf(file.text);
            if (!document.root)
            {
                problem = path + ", " + document.problem;
                return std::nullopt;
            }
            return document.root;
        }

        bool allDigits(std::string_view text)
        {
            return !text.empty() && std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
        }

        std::vector<std::string> libraryFolders(const std::string& root, std::vector<std::string>& problems)
        {
            std::vector<std::string> folders = {root};
            std::string              problem;
            const std::string        list = root + "/steamapps/libraryfolders.vdf";
            std::error_code          missing;
            if (!fs::exists(list, missing))
                return folders;
            const std::optional<VdfNode> parsed = parsedFile(list, problem);
            if (!parsed)
            {
                problems.push_back(problem);
                return folders;
            }
            const VdfNode* libraries = parsed->child("libraryfolders");
            if (!libraries)
                return folders;
            std::set<std::string> seen;
            std::error_code       unreadable;
            seen.insert(fs::weakly_canonical(root, unreadable).string());
            for (const VdfNode& library : libraries->children)
            {
                const VdfNode* path = library.child("path");
                if (!path || path->block || path->value.empty())
                    continue;
                if (seen.insert(fs::weakly_canonical(path->value, unreadable).string()).second)
                    folders.push_back(path->value);
            }
            return folders;
        }

        const VdfNode* appsOf(const VdfNode& root)
        {
            return root.descendant({"UserLocalConfigStore", "Software", "Valve", "Steam", "apps"});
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
                    notes->push_back(sandboxedLauncherNote("Steam", place.sandbox, place.root));
            }
            return system;
        }

        Game listed(const SteamApp& app, const std::string& options, bool launcherRuns)
        {
            Game game;
            game.key           = gameKey(steamName, app.id);
            game.launcher      = "Steam";
            game.name          = app.name.empty() ? "app " + app.id : app.name;
            game.launchOptions = options;
            game.on            = launchRunsVkDaedalus(options);
            game.launcherRuns  = launcherRuns;
            game.recordedAs    = game.key;
            return game;
        }
    }

    std::vector<SteamPlace> steamPlaces(const std::string& home, const std::string& dataHome)
    {
        std::vector<SteamPlace> places;
        std::set<std::string>   seen;
        std::error_code         unreadable;
        const auto              add = [&](const std::string& root, const std::string& pidFile, std::string_view sandbox) {
            if (!fs::is_directory(root + "/steamapps", unreadable))
                return;
            const std::string real = fs::weakly_canonical(root, unreadable).string();
            if (seen.insert(real).second)
                places.push_back({real, pidFile, std::string(sandbox)});
        };
        for (const KnownPlace& known : placesUnderHome)
            add(home + "/" + std::string(known.root), home + "/" + std::string(known.pidFile), known.sandbox);
        add(dataHome + "/Steam", home + "/.steam/steam.pid", "");
        return places;
    }

    std::string steamAccountFolderOf(std::string_view steamId64)
    {
        uint64_t id = 0;
        const auto [end, error] = std::from_chars(steamId64.data(), steamId64.data() + steamId64.size(), id);
        if (error != std::errc() || end != steamId64.data() + steamId64.size() || id <= steamId64Base)
            return {};
        return std::to_string(id - steamId64Base);
    }

    Steam readSteam(const SteamPlace& place)
    {
        Steam steam;
        steam.place = place;
        std::error_code unreadable;
        for (const std::string& library : libraryFolders(place.root, steam.problems))
        {
            const std::string apps = library + "/steamapps";
            if (!fs::is_directory(apps, unreadable))
                continue;
            std::vector<std::string> manifests;
            for (const fs::directory_entry& entry : fs::directory_iterator(apps, unreadable))
            {
                const std::string name = entry.path().filename().string();
                if (name.rfind("appmanifest_", 0) == 0 && entry.path().extension() == ".acf")
                    manifests.push_back(entry.path().string());
            }
            std::sort(manifests.begin(), manifests.end());
            for (const std::string& manifest : manifests)
            {
                std::string                  problem;
                const std::optional<VdfNode> parsed = parsedFile(manifest, problem);
                const VdfNode*               state  = parsed ? parsed->child("AppState") : nullptr;
                const VdfNode*               id     = state ? state->child("appid") : nullptr;
                if (!id || !allDigits(id->value))
                {
                    steam.problems.push_back(problem.empty() ? manifest + " names no app" : problem);
                    continue;
                }
                if (id->value == steamRedistributablesAppId)
                    continue;
                SteamApp app;
                app.id = id->value;
                if (const VdfNode* name = state->child("name"))
                    app.name = name->value;
                if (const VdfNode* folder = state->child("installdir"); folder && !folder->value.empty())
                {
                    app.folder = apps + "/common/" + folder->value;
                    app.tool   = fs::exists(app.folder + "/toolmanifest.vdf", unreadable);
                }
                steam.apps.push_back(std::move(app));
            }
        }
        std::sort(steam.apps.begin(), steam.apps.end(), [](const SteamApp& a, const SteamApp& b) { return a.name < b.name; });

        const std::string    userdata = place.root + "/userdata";
        std::vector<std::string> folders;
        for (const fs::directory_entry& entry : fs::directory_iterator(userdata, unreadable))
        {
            const std::string name = entry.path().filename().string();
            if (allDigits(name) && name != "0" && fs::exists(entry.path() / "config" / "localconfig.vdf", unreadable))
                folders.push_back(name);
        }
        std::sort(folders.begin(), folders.end());
        std::string recent;
        std::string problem;
        if (const std::optional<VdfNode> logins = parsedFile(place.root + "/config/loginusers.vdf", problem))
            if (const VdfNode* users = logins->child("users"))
                for (const VdfNode& user : users->children)
                    if (const VdfNode* most = user.child("MostRecent"); most && most->value == "1")
                        recent = steamAccountFolderOf(user.key);
        std::string chosen;
        if (!recent.empty() && std::find(folders.begin(), folders.end(), recent) != folders.end())
            chosen = recent;
        else if (folders.size() == 1)
            chosen = folders.front();
        if (chosen.empty())
            steam.accountProblem = folders.empty() ? "no account has signed in to the Steam at " + place.root
                                                   : "the Steam at " + place.root + " has several accounts and names none as the last one signed in";
        else
            steam.account = SteamAccount{chosen, userdata + "/" + chosen + "/config/localconfig.vdf"};
        return steam;
    }

    bool steamRuns(const SteamPlace& place, const std::string& processFolder)
    {
        std::ifstream file(place.pidFile);
        std::string   pid;
        if (!(file >> pid) || !allDigits(pid))
            return false;
        std::ifstream nameFile(processFolder + "/" + pid + "/comm");
        std::string   name;
        return static_cast<bool>(std::getline(nameFile, name)) && name == "steam";
    }

    SteamOptions steamLaunchOptionsIn(std::string_view localConfig, std::string_view appId)
    {
        SteamOptions      read;
        const VdfDocument document = parseVdf(localConfig);
        if (!document.root)
        {
            read.problem = document.problem;
            return read;
        }
        const VdfNode* apps = appsOf(*document.root);
        if (!apps || !apps->block)
        {
            read.problem = "the file has no list of apps";
            return read;
        }
        const VdfNode* app     = apps->child(appId);
        const VdfNode* options = app ? app->child("LaunchOptions") : nullptr;
        if (options && options->block)
        {
            read.problem = "the launch options of app " + std::string(appId) + " are not a text";
            return read;
        }
        read.options = options ? options->value : std::string();
        return read;
    }

    std::optional<std::string> withSteamLaunchOptions(
        std::string_view localConfig, std::string_view appId, std::string_view options, std::string& problem)
    {
        const VdfDocument document = parseVdf(localConfig);
        if (!document.root)
        {
            problem = document.problem;
            return std::nullopt;
        }
        const VdfNode* apps = appsOf(*document.root);
        if (!apps || !apps->block)
        {
            problem = "the file has no list of apps";
            return std::nullopt;
        }
        const VdfNode* app = apps->child(appId);
        if (app && !app->block)
        {
            problem = "app " + std::string(appId) + " is not a block of settings";
            return std::nullopt;
        }
        const VdfNode* current = app ? app->child("LaunchOptions") : nullptr;
        if (current && current->block)
        {
            problem = "the launch options of app " + std::string(appId) + " are not a text";
            return std::nullopt;
        }
        std::string text;
        if (!current && options.empty())
            return std::string(localConfig);
        if (current && options.empty())
            text = withoutVdfNode(localConfig, app->children.size() == 1 ? *app : *current);
        else if (current)
            text = withVdfValue(localConfig, *current, options);
        else if (app)
            text = withVdfLines(localConfig, *app, {vdfEntry("LaunchOptions", options)});
        else
            text = withVdfLines(localConfig, *apps, {vdfBlockOf(appId, {vdfEntry("LaunchOptions", options)}, vdfLineEnd(localConfig))});
        const SteamOptions written = steamLaunchOptionsIn(text, appId);
        if (!written.options || *written.options != options)
        {
            problem = "the changed text does not read back as it was written" + (written.problem.empty() ? "" : ": " + written.problem);
            return std::nullopt;
        }
        return text;
    }

    Games steamGames(const GamesEnvironment& environment)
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
            games.games.push_back(listed(app, *options.options, runs));
        }
        return games;
    }

    SwitchPlan planSteamSwitches(const GamesEnvironment& environment, const std::vector<GameSwitch>& switches)
    {
        const std::optional<SteamPlace> place = systemSteam(environment, nullptr);
        if (!place)
            return refusedPlan("no Steam is installed for this user");
        const Steam steam = readSteam(*place);
        if (!steam.account)
            return refusedPlan(steam.accountProblem);
        if (steamRuns(*place, environment.processFolder))
            return refusedPlan(runningLauncherProblem("Steam"));
        const std::string& path = steam.account->localConfig;
        const FileText     file = readFileText(path);
        if (!file.exists || !file.problem.empty())
            return refusedPlan(file.problem.empty() ? path + " does not exist" : file.problem);
        std::string       text = file.text;
        std::vector<Game> changed;
        for (const GameSwitch& wanted : switches)
        {
            const auto app = std::find_if(steam.apps.begin(), steam.apps.end(),
                                          [&](const SteamApp& candidate) { return !candidate.tool && gameKey(steamName, candidate.id) == wanted.key; });
            if (app == steam.apps.end())
                return refusedPlan("there is no game " + wanted.key);
            const SteamOptions before = steamLaunchOptionsIn(text, app->id);
            if (!before.options)
                return refusedPlan(path + ": " + before.problem);
            const std::string after = wanted.on ? launchWithVkDaedalus(*before.options) : launchWithoutVkDaedalus(*before.options);
            std::string       problem;
            const std::optional<std::string> edited = withSteamLaunchOptions(text, app->id, after, problem);
            if (!edited)
                return refusedPlan(path + ": " + problem);
            text = *edited;
            changed.push_back(listed(*app, after, false));
        }
        SwitchPlan plan;
        plan.changes.push_back({path, file.text, text, "Steam's file", std::move(changed)});
        return plan;
    }
}
