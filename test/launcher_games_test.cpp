#include "../src/launchers/games.hpp"
#include "../src/launchers/launched_game.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sqlite3.h>
#include <sstream>
#include <string>

using namespace vkBasalt;
namespace fs = std::filesystem;

static int failures = 0;

static void expect(bool ok, const std::string& what)
{
    if (!ok)
    {
        std::printf("FAIL %s\n", what.c_str());
        failures++;
    }
}

static void write(const fs::path& path, const std::string& text)
{
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary | std::ios::trunc) << text;
}

static std::string read(const fs::path& path)
{
    std::ifstream     file(path, std::ios::binary);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

static void expectFile(const fs::path& path, const std::string& wanted, const std::string& what)
{
    const std::string got = read(path);
    expect(got == wanted, what + ": got [" + got + "]");
}

static GamesEnvironment emptyHome(const fs::path& work)
{
    fs::remove_all(work);
    write(work / "bin/vkdaedalus-run", "#!/bin/sh\n");
    fs::permissions(work / "bin/vkdaedalus-run", fs::perms::owner_all);
    fs::create_directories(work / "proc");
    fs::create_directories(work / "home");
    GamesEnvironment environment;
    environment.home          = (work / "home").string();
    environment.dataHome      = (work / "home/.local/share").string();
    environment.configHome    = (work / "home/.config").string();
    environment.searchPath    = (work / "bin").string();
    environment.processFolder = (work / "proc").string();
    return environment;
}

static Game gameNamed(const GamesEnvironment& environment, const std::string& key)
{
    const Games games = readGames(environment);
    for (const Game& game : games.games)
        if (game.key == key)
            return game;
    expect(false, "no game " + key + " is listed" + (games.notes.empty() ? "" : ": " + games.notes.front()));
    return {};
}

static GameSwitchResult switchOne(const GamesEnvironment& environment, const std::string& key, bool on)
{
    const std::vector<GameSwitch> one = {{key, on}};
    return switchGames(environment, one);
}

static void expectSwitch(const GamesEnvironment& environment, const std::string& key, bool on)
{
    const GameSwitchResult result = switchOne(environment, key, on);
    expect(result.problem.empty() && result.changed.size() == 1 && result.changed[0].on == on && result.changed[0].key == key,
           key + (on ? " switches on" : " switches off") + (result.problem.empty() ? "" : ": " + result.problem));
    expect(gameNamed(environment, key).on == on, key + (on ? " is listed as on" : " is listed as off"));
}

static void makeLutrisDatabase(const fs::path& path)
{
    fs::create_directories(path.parent_path());
    sqlite3*          database = nullptr;
    const char* const rows     = "CREATE TABLE games (id INTEGER PRIMARY KEY, name TEXT, runner TEXT, installed INTEGER, configpath TEXT);"
                                 "INSERT INTO games VALUES (1, 'Nightline: Director''s Cut', 'wine', 1, 'nightline-1');"
                                 "INSERT INTO games VALUES (2, 'aurora drift', 'linux', 1, 'aurora-2');"
                                 "INSERT INTO games VALUES (3, 'Gone', 'linux', 0, 'gone-3');"
                                 "INSERT INTO games VALUES (4, 'By Steam', 'steam', 1, 'by-steam-4');"
                                 "INSERT INTO games VALUES (5, 'By Flatpak', 'flatpak', 1, 'by-flatpak-5');"
                                 "INSERT INTO games VALUES (6, 'Never set up', 'linux', 1, NULL);";
    expect(sqlite3_open(path.c_str(), &database) == SQLITE_OK && sqlite3_exec(database, rows, nullptr, nullptr, nullptr) == SQLITE_OK, "the database is made");
    sqlite3_close(database);
}

static void lutris(const fs::path& work)
{
    const GamesEnvironment environment = emptyHome(work);
    const fs::path         data        = fs::path(environment.dataHome) / "lutris";
    const std::string      nightline   = "game:\n  exe: drive_c/nightline.exe\nsystem:\n  env:\n    MARK: '1'\n  prefix_command: mangohud --dlsym\nwine:\n  version: ge-proton\n";
    const std::string      aurora      = "game:\n  exe: /games/aurora/start.sh\n";
    makeLutrisDatabase(data / "pga.db");
    write(data / "games/nightline-1.yml", nightline);
    write(data / "games/aurora-2.yml", aurora);

    const Games listed = readGames(environment);
    expect(listed.notes.empty(), "a sound Lutris library lists without a note" + (listed.notes.empty() ? "" : ": " + listed.notes.front()));
    expect(listed.games.size() == 2 && listed.games[0].key == "lutris:2" && listed.games[1].key == "lutris:1",
           "the installed games are listed by name, without what Steam or Flatpak starts: " + std::to_string(listed.games.size()));
    if (listed.games.size() != 2)
        return;
    expect(listed.games[1].name == "Nightline: Director's Cut" && listed.games[1].launcher == "Lutris" && listed.games[1].launchOptions == "mangohud --dlsym"
               && !listed.games[1].on && !listed.games[1].launcherRuns,
           "a game carries its name and its command prefix");
    expect(listed.games[1].recordedAs == "lutris:Nightline: Director's Cut", "it is recorded under the name Lutris tells the game");

    expectSwitch(environment, "lutris:1", true);
    expectFile(data / "games/nightline-1.yml",
               "game:\n  exe: drive_c/nightline.exe\nsystem:\n  env:\n    MARK: '1'\n  prefix_command: 'mangohud --dlsym vkdaedalus-run'\nwine:\n  version: ge-proton\n",
               "it runs behind the game's own prefix");
    expectFile(data / "games/nightline-1.yml.before-vkdaedalus", nightline, "the file as it was is kept beside it");
    expectSwitch(environment, "lutris:1", false);
    expect(gameNamed(environment, "lutris:1").launchOptions == "mangohud --dlsym", "switched off, the game has the prefix it had");

    expectSwitch(environment, "lutris:2", true);
    expectFile(data / "games/aurora-2.yml", "system:\n  prefix_command: 'vkdaedalus-run'\n" + aurora, "a game without a prefix gets one");
    expectSwitch(environment, "lutris:2", false);
    expectFile(data / "games/aurora-2.yml", aurora, "switched off, its file is what it was");

    write(data / "system.yml", "system:\n  prefix_command: gamemoderun\n");
    expect(gameNamed(environment, "lutris:2").launchOptions == "gamemoderun", "a game without a prefix has the one of every game");
    expectSwitch(environment, "lutris:2", true);
    expectFile(data / "games/aurora-2.yml", "system:\n  prefix_command: 'gamemoderun vkdaedalus-run'\n" + aurora, "and keeps it when switched on");
    expectSwitch(environment, "lutris:2", false);
    expectFile(data / "games/aurora-2.yml", aurora, "switched off, it follows every game's again");
    write(data / "runners/linux.yml", "system:\n  prefix_command: vkdaedalus-run --profile cinematic\n");
    expect(gameNamed(environment, "lutris:2").on, "its runner's prefix goes before every game's");
    expectSwitch(environment, "lutris:2", false);
    expectFile(data / "games/aurora-2.yml", "system:\n  prefix_command: ''\n" + aurora, "switched off against its runner, its own prefix is empty");
    expectSwitch(environment, "lutris:2", true);
    expectFile(data / "games/aurora-2.yml", "system:\n  prefix_command: 'vkdaedalus-run'\n" + aurora, "and on again without the runner's profile");

    for (const char* open : {"it's", "env A=1 \\"})
    {
        const std::string unfinished = std::string("system:\n  prefix_command: ") + open + "\n";
        write(data / "games/aurora-2.yml", unfinished);
        expect(switchOne(environment, "lutris:2", true).problem.find("ends inside a quote or in a backslash") != std::string::npos,
               std::string("a prefix nothing can stand behind is refused: ") + open);
        expectFile(data / "games/aurora-2.yml", unfinished, "and left as it is");
    }

    write(data / "games/aurora-2.yml", "game: {exe: a}\nsystem: {gamemode: true}\n");
    const GameSwitchResult braces = switchGames(environment, {{"lutris:1", true}, {"lutris:2", false}});
    expect(braces.problem.find("aurora-2.yml, it is not laid out") != std::string::npos && !gameNamed(environment, "lutris:1").on,
           "a file it cannot edit is named, and the call writes nothing: " + braces.problem);
    expect(switchOne(environment, "lutris:4", true).problem == "there is no game lutris:4", "a game Steam starts is not switched here");

    const fs::path moved = fs::path(environment.configHome) / "lutris/games";
    write(moved / "aurora-2.yml", "system:\n  prefix_command: vkdaedalus-run\n");
    write(moved / "nightline-1.yml", nightline);
    expect(gameNamed(environment, "lutris:2").on, "where Lutris has a folder in the configuration folder, its files are read there");

    write(fs::path(environment.home) / ".var/app/net.lutris.Lutris/data/lutris/pga.db", "");
    const Games both = readGames(environment);
    expect(both.notes.size() == 1 && both.notes[0].find("Lutris is installed as a Flatpak") == 0, "a sandboxed Lutris is named");
}

static std::string heroicFile(const std::string& id, const std::string& wrappers)
{
    return "{\n  \"" + id + "\": {\n    \"winePrefix\": \"/games/prefix\",\n    \"wrapperOptions\": " + wrappers
           + ",\n    \"DXVKFpsCap\": \"60\",\n    \"maxSharpness\": 2\n  },\n  \"version\": \"v0\",\n  \"explicit\": true\n}";
}

static void heroic(const fs::path& work)
{
    const GamesEnvironment environment = emptyHome(work);
    const fs::path         folder      = fs::path(environment.configHome) / "heroic";
    write(folder / "store_cache/legendary_library.json",
          R"({"library":[{"app_name":"Sugar","title":"Rocket Orchard","is_installed":false,"install":{}},{"app_name":"SugarDlc","title":"Rocket Orchard Hats","install":{"is_dlc":true}},{"app_name":"Other","title":"Not here","is_installed":true}]})");
    write(folder / "legendaryConfig/legendary/installed.json", R"({"Sugar":{"app_name":"Sugar","title":"Rocket Orchard"},"SugarDlc":{"is_dlc":true}})");
    write(folder / "legendaryConfig/legendary/third-party-installed.json", R"([["Managed","Windows"]])");
    write(folder / "store_cache/gog_library.json", R"({"games":[{"app_name":"1207658924","title":"Aurora Drift"},{"app_name":"gog-redist","title":"Redistributables","install":{"is_dlc":true}}]})");
    write(folder / "gog_store/installed.json", R"({"installed":[{"appName":"1207658924"},{"appName":"gog-redist"}]})");
    write(folder / "store_cache/nile_library.json", R"({"library":[{"app_name":"amzn1.adg.product.7","title":"Lanternfish"}]})");
    write(folder / "nile_config/nile/installed.json", R"([{"id":"amzn1.adg.product.7","version":"1"}])");
    write(folder / "sideload_apps/library.json",
          R"({"games":[{"app_name":"side1","title":"Homebrew","is_installed":true,"browserUrl":""},{"app_name":"side2","title":"A web page","is_installed":true,"browserUrl":"https://example.org"}]})");
    write(folder / "config.json", R"({"defaultSettings":{"wrapperOptions":[{"exe":"gamemoderun","args":""}]},"version":"v0"})");
    const std::string sugar = heroicFile("Sugar", "[]");
    write(folder / "GamesConfig/Sugar.json", sugar);

    const Games              listed = readGames(environment);
    std::map<std::string, Game> byKey;
    for (const Game& game : listed.games)
        byKey[game.key] = game;
    expect(listed.notes.empty(), "a sound Heroic library lists without a note" + (listed.notes.empty() ? "" : ": " + listed.notes.front()));
    expect(byKey.size() == 5 && byKey.contains("heroic:Sugar") && byKey.contains("heroic:Managed") && byKey.contains("heroic:1207658924")
               && byKey.contains("heroic:amzn1.adg.product.7") && byKey.contains("heroic:side1"),
           "the installed games of every store are listed, without extras, redistributables and web pages: " + std::to_string(byKey.size()));
    expect(byKey["heroic:Sugar"].name == "Rocket Orchard" && byKey["heroic:Sugar"].launcher == "Heroic" && byKey["heroic:Sugar"].recordedAs == "heroic:Sugar",
           "a game carries the title its store gave it");
    expect(byKey["heroic:Sugar"].launchOptions.empty() && byKey["heroic:side1"].launchOptions == "gamemoderun", "a game without a file has the wrappers of every game");

    expectSwitch(environment, "heroic:Sugar", true);
    expectFile(folder / "GamesConfig/Sugar.json",
               heroicFile("Sugar", "[\n      {\n        \"exe\": \"/usr/bin/env\",\n        \"args\": \"vkdaedalus-run\"\n      }\n    ]"),
               "a wrapper is added and every other line of the file stays");
    expectSwitch(environment, "heroic:Sugar", false);
    expectFile(folder / "GamesConfig/Sugar.json", sugar, "switched off, its file is what it was");

    expectSwitch(environment, "heroic:side1", true);
    expect(gameNamed(environment, "heroic:side1").launchOptions == "gamemoderun /usr/bin/env vkdaedalus-run", "a game without a file keeps the wrappers of every game in front");
    expect(!fs::exists(folder / "GamesConfig/side1.json.before-vkdaedalus"), "a file that was not there leaves no copy");
    expectSwitch(environment, "heroic:side1", false);
    expectFile(folder / "GamesConfig/side1.json", "{\n  \"side1\": {},\n  \"version\": \"v0\",\n  \"explicit\": true\n}", "switched off, it follows every game's again");

    write(folder / "GamesConfig/Sugar.json",
          heroicFile("Sugar", R"([{"exe":"env","args":"A=1 vkdaedalus-run --profile cinematic"},{"exe":"/usr/bin/vkdaedalus-run","args":"--profile x mangohud --dlsym"}])"));
    expect(gameNamed(environment, "heroic:Sugar").on, "a wrapper that runs it by its path or in its arguments counts");
    expectSwitch(environment, "heroic:Sugar", false);
    expect(gameNamed(environment, "heroic:Sugar").launchOptions == "env A=1 mangohud --dlsym", "taken out, what it started stays: " + gameNamed(environment, "heroic:Sugar").launchOptions);

    fs::create_symlink("some-computer-4242", folder / "SingletonLock");
    const std::string before = read(folder / "GamesConfig/Sugar.json");
    write(fs::path(environment.processFolder) / "4242/cmdline", std::string("/opt/Heroic/heroic\0--type=main\0", 32));
    expect(switchOne(environment, "heroic:Sugar", true).problem.find("Heroic is running") == 0 && read(folder / "GamesConfig/Sugar.json") == before,
           "while Heroic runs nothing is written");
    expect(gameNamed(environment, "heroic:Sugar").launcherRuns, "and its games say so");
    write(fs::path(environment.processFolder) / "4242/cmdline", std::string("bash\0", 5));
    expect(!gameNamed(environment, "heroic:Sugar").launcherRuns, "another program with the process id of a Heroic that crashed is not Heroic");

    write(folder / "GamesConfig/Sugar.json", "{\"Sugar\": ");
    const Games broken = readGames(environment);
    expect(broken.games.size() == 4 && broken.notes.size() == 1 && broken.notes[0].find("Sugar.json is not valid JSON") != std::string::npos,
           "a broken file is named and the other games are listed");
    expect(switchOne(environment, "heroic:Sugar", true).problem.find("is not valid JSON") != std::string::npos, "and is not written to");
}

static void faugus(const fs::path& work)
{
    const GamesEnvironment environment = emptyHome(work);
    const fs::path         file        = fs::path(environment.dataHome) / "faugus-launcher/games.json";
    const std::string      games =
        "[\n    {\n        \"gameid\": \"aurora-drift\",\n        \"title\": \"Aurora Drift ü\",\n        \"launch_arguments\": \"PROTON_LOG=1\\nmangohud\",\n        \"playtime\": 12.5,\n"
        "        \"hidden\": false\n    },\n    {\n        \"gameid\": \"by-steam\",\n        \"title\": \"By Steam\",\n        \"runner\": \"Steam\",\n        \"launch_arguments\": \"\"\n    },\n"
        "    {\n        \"gameid\": \"nightline\",\n        \"title\": \"Nightline\",\n        \"launch_arguments\": \"\"\n    }\n]";
    write(file, games);
    const Games listed = readGames(environment);
    expect(listed.games.size() == 2 && listed.games[0].key == "faugus:aurora-drift" && listed.games[0].name == "Aurora Drift ü" && listed.games[1].key == "faugus:nightline",
           "the games are listed without the one Steam starts: " + std::to_string(listed.games.size()));

    const GameSwitchResult on = switchGames(environment, {{"faugus:aurora-drift", true}, {"faugus:nightline", true}});
    expect(on.problem.empty() && on.changed.size() == 2, "two games of one file switch on in one write: " + on.problem);
    expect(gameNamed(environment, "faugus:aurora-drift").launchOptions == "PROTON_LOG=1\nmangohud\nvkdaedalus-run", "it is a line of its own behind the others");
    expect(gameNamed(environment, "faugus:nightline").launchOptions == "vkdaedalus-run", "or the only one");
    expectFile(file.string() + ".before-vkdaedalus", games, "the file as it was is kept beside it");
    const GameSwitchResult off = switchGames(environment, {{"faugus:aurora-drift", false}, {"faugus:nightline", false}});
    expect(off.problem.empty(), "both switch off: " + off.problem);
    expectFile(file, games, "and the file is what it was");

    write(fs::path(environment.processFolder) / "77/cmdline", std::string("/usr/bin/python3\0-m\0faugus.tray_only\0", 37));
    expect(switchOne(environment, "faugus:nightline", true).problem.find("Faugus Launcher is running") == 0 && gameNamed(environment, "faugus:nightline").launcherRuns,
           "while Faugus runs nothing is written");
}

static void together(const fs::path& work)
{
    const GamesEnvironment environment = emptyHome(work);
    expect(readGames(environment).games.empty() && readGames(environment).notes.empty(), "a home without a launcher lists nothing and has no note");
    for (const char* key : {"steam:1", "lutris:1", "heroic:a", "faugus:a"})
        expect(switchOne(environment, key, true).problem.find("is installed for this user") != std::string::npos, std::string("without its launcher ") + key + " is refused");
    expect(switchOne(environment, "other:1", true).problem == "there is no game other:1", "a key of no launcher is refused");

    makeLutrisDatabase(fs::path(environment.dataHome) / "lutris/pga.db");
    const fs::path aurora = fs::path(environment.dataHome) / "lutris/games/aurora-2.yml";
    const fs::path file   = fs::path(environment.dataHome) / "faugus-launcher/games.json";
    write(aurora, "game: {}\n");
    write(file, R"([{"gameid":"nightline","title":"Nightline","launch_arguments":""}])");
    const GameSwitchResult both = switchGames(environment, {{"faugus:nightline", true}, {"lutris:2", true}});
    expect(both.problem.empty() && both.changed.size() == 2, "games of two launchers switch in one call: " + both.problem);
    const std::string before = read(aurora);
    const GameSwitchResult gone = switchGames(environment, {{"lutris:2", false}, {"faugus:gone", false}});
    expect(gone.problem == "there is no game faugus:gone" && read(aurora) == before,
           "a game the second launcher does not have leaves the first launcher's file as it is");

    fs::permissions(file, fs::perms::owner_read);
    const GameSwitchResult half = switchGames(environment, {{"lutris:2", false}, {"faugus:nightline", false}});
    expect(half.changed.size() == 1 && half.changed[0].key == "lutris:2" && half.problem.find("is read-only") != std::string::npos,
           "where one file cannot be written, the games that did change are told beside the problem: " + half.problem);
}

static std::string launchedIn(const std::map<std::string, std::string>& environment)
{
    return launchedGameKey([&](const char* name) {
        const auto set = environment.find(name);
        return set == environment.end() ? nullptr : set->second.c_str();
    });
}

static void whichGameRuns()
{
    expect(launchedIn({{"SteamAppId", "3241660"}}) == "steam:3241660", "a Steam app id names the game");
    expect(launchedIn({}).empty() && launchedIn({{"SteamAppId", ""}}).empty(), "no app id names no game");
    expect(launchedIn({{"SteamAppId", "0"}}).empty(), "the 0 Steam gives a shortcut names no game");
    expect(launchedIn({{"SteamAppId", "3029876543"}}).empty(), "a shortcut's number is no app id");
    for (const char* id : {"12a", "-3", "12345678901", "0220"})
        expect(launchedIn({{"SteamAppId", id}}).empty(), std::string(id) + " is no app id");
    expect(launchedIn({{"HEROIC_APP_NAME", "Sugar"}, {"SteamAppId", "0"}}) == "heroic:Sugar", "Heroic names its game");
    expect(launchedIn({{"HEROIC_APP_NAME", "Sugar"}, {"UMU_ID", "umu-292030"}, {"SteamAppId", "292030"}}) == "heroic:Sugar",
           "the app id umu gives a game Heroic starts is not Steam's");
    expect(launchedIn({{"UMU_ID", "umu-292030"}, {"SteamAppId", "292030"}}).empty(), "nor is it when nothing else names the game");
    expect(launchedIn({{"LUTRIS_GAME_UUID", "7"}, {"GAME_NAME", " Nightline: Director's Cut "}}) == "lutris:Nightline: Director's Cut", "Lutris names its game by its name");
    expect(launchedIn({{"GAME_NAME", "Anything"}}).empty(), "a GAME_NAME without Lutris names no game");
    expect(launchedIn({{"LUTRIS_GAME_UUID", "7"}, {"GAME_NAME", "two\nlines"}}).empty(), "a name that would break the record names no game");
    expect(launchedIn({{"FAUGUSID", "nightline"}}) == "faugus:nightline", "Faugus names its game");
    expect(launchedIn({{"SteamAppId", "220"}, {"LUTRIS_GAME_UUID", "7"}, {"GAME_NAME", "Steam"}}) == "steam:220", "a game of a Steam that Lutris started is Steam's");
}

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::printf("usage: launcher-games-test <work folder>\n");
        return 2;
    }
    const fs::path work = argv[1];
    lutris(work / "lutris");
    heroic(work / "heroic");
    faugus(work / "faugus");
    together(work / "together");
    whichGameRuns();
    if (failures == 0)
        std::printf("launcher games: all cases passed\n");
    return failures == 0 ? 0 : 1;
}
