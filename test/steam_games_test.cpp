#include "../src/launchers/games.hpp"
#include "../src/launchers/steam.hpp"
#include "../src/launchers/vdf.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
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

static std::string manifest(const std::string& id, const std::string& name, const std::string& folder)
{
    return "\"AppState\"\n{\n\t\"appid\"\t\t\"" + id + "\"\n\t\"name\"\t\t\"" + name + "\"\n\t\"installdir\"\t\t\"" + folder + "\"\n}\n";
}

static const std::string localConfig =
    "\"UserLocalConfigStore\"\n"
    "{\n"
    "\t\"Broadcast\"\n"
    "\t{\n"
    "\t\t\"Permissions\"\t\t\"1\"\n"
    "\t}\n"
    "\t\"Software\"\n"
    "\t{\n"
    "\t\t\"Valve\"\n"
    "\t\t{\n"
    "\t\t\t\"Steam\"\n"
    "\t\t\t{\n"
    "\t\t\t\t\"apps\"\n"
    "\t\t\t\t{\n"
    "\t\t\t\t\t\"220\"\n"
    "\t\t\t\t\t{\n"
    "\t\t\t\t\t\t\"LastPlayed\"\t\t\"1797000000\"\n"
    "\t\t\t\t\t\t\"LaunchOptions\"\t\t\"DXVK_CONFIG=\\\"d3d11.maxTessFactor = 8\\\" %command% -novid\"\n"
    "\t\t\t\t\t}\n"
    "\t\t\t\t\t\"620\"\n"
    "\t\t\t\t\t{\n"
    "\t\t\t\t\t\t\"LastPlayed\"\t\t\"1797000001\"\n"
    "\t\t\t\t\t}\n"
    "\t\t\t\t}\n"
    "\t\t\t\t\"LastPlayedTimesSyncTime\"\t\t\"1797000002\"\n"
    "\t\t\t}\n"
    "\t\t}\n"
    "\t}\n"
    "}\n";

static void fileRules()
{
    const SteamOptions quoted = steamLaunchOptionsIn(localConfig, "220");
    expect(quoted.options && *quoted.options == "DXVK_CONFIG=\"d3d11.maxTessFactor = 8\" %command% -novid", "escaped quotes read back as quotes");
    const SteamOptions none = steamLaunchOptionsIn(localConfig, "620");
    expect(none.options && none.options->empty(), "an app with no launch options reads as empty");
    const SteamOptions unknown = steamLaunchOptionsIn(localConfig, "999");
    expect(unknown.options && unknown.options->empty(), "an app Steam has no block for reads as empty");

    std::string                      problem;
    const std::string                wanted  = "FOO=\"a b\" vkdaedalus-run %command% C:\\path";
    const std::optional<std::string> changed = withSteamLaunchOptions(localConfig, "220", wanted, problem);
    expect(changed.has_value(), "an existing value is replaced: " + problem);
    if (changed)
    {
        const size_t from = localConfig.find("\"DXVK_CONFIG");
        const size_t to   = localConfig.find('\n', from);
        expect(changed->substr(0, from) == localConfig.substr(0, from), "nothing before the value changes");
        expect(changed->substr(changed->size() - (localConfig.size() - to)) == localConfig.substr(to), "nothing after the value changes");
        expect(changed->find("\"FOO=\\\"a b\\\" vkdaedalus-run %command% C:\\\\path\"") != std::string::npos, "quotes and backslashes are escaped");
        const SteamOptions back = steamLaunchOptionsIn(*changed, "220");
        expect(back.options && *back.options == wanted, "the new value reads back");
    }

    const std::optional<std::string> added = withSteamLaunchOptions(localConfig, "620", "vkdaedalus-run %command%", problem);
    expect(added.has_value(), "a missing key is added: " + problem);
    if (added)
        expect(added->find("\t\t\t\t\t\t\"LastPlayed\"\t\t\"1797000001\"\n\t\t\t\t\t\t\"LaunchOptions\"\t\t\"vkdaedalus-run %command%\"\n\t\t\t\t\t}\n")
                   != std::string::npos,
               "the new key is a line of its own, indented like its neighbours, before the closing brace");

    const std::optional<std::string> created = withSteamLaunchOptions(localConfig, "999", "vkdaedalus-run %command%", problem);
    expect(created.has_value(), "a missing app is added: " + problem);
    if (created)
        expect(created->find("\t\t\t\t\t\"999\"\n\t\t\t\t\t{\n\t\t\t\t\t\t\"LaunchOptions\"\t\t\"vkdaedalus-run %command%\"\n\t\t\t\t\t}\n\t\t\t\t}\n")
                   != std::string::npos,
               "the new app is a block at the end of the list of apps");

    for (const char* app : {"220", "620", "999"})
    {
        const SteamOptions               was = steamLaunchOptionsIn(localConfig, app);
        const std::optional<std::string> set = withSteamLaunchOptions(localConfig, app, "vkdaedalus-run %command%", problem);
        const std::optional<std::string> put = set ? withSteamLaunchOptions(*set, app, *was.options, problem) : std::nullopt;
        expect(put && *put == localConfig, std::string("set and put back, the file of app ") + app + " is byte for byte what it was");
    }
    const std::optional<std::string> cleared = withSteamLaunchOptions(localConfig, "220", "", problem);
    expect(cleared && cleared->find("LaunchOptions") == std::string::npos && cleared->find("\"LastPlayed\"\t\t\"1797000000\"\n\t\t\t\t\t}") != std::string::npos,
           "cleared options leave no empty key behind");

    const std::optional<std::string> same = withSteamLaunchOptions(localConfig, "620", "", problem);
    expect(same && *same == localConfig, "clearing options that are not set changes nothing");

    std::string windows = localConfig;
    for (size_t at = windows.find('\n'); at != std::string::npos; at = windows.find('\n', at + 2))
        windows.replace(at, 1, "\r\n");
    const std::optional<std::string> kept = withSteamLaunchOptions(windows, "620", "vkdaedalus-run %command%", problem);
    expect(kept && kept->find("\"LaunchOptions\"\t\t\"vkdaedalus-run %command%\"\r\n") != std::string::npos
               && kept->find("\"\n") == std::string::npos,
           "a file with Windows line ends keeps them");

    const std::optional<std::string> broken = withSteamLaunchOptions(localConfig.substr(0, localConfig.size() - 3), "220", "x", problem);
    expect(!broken && problem.find("never closed") != std::string::npos, "a file cut short is refused: " + problem);
    const std::optional<std::string> noApps = withSteamLaunchOptions("\"UserLocalConfigStore\"\n{\n}\n", "220", "x", problem);
    expect(!noApps && problem == "the file has no list of apps", "a file without the list of apps is refused");
    const VdfDocument unterminated = parseVdf("\"a\"\t\"b");
    expect(!unterminated.root && unterminated.problem == "line 1: a quoted text has no closing quote", "an open quote is named with its line");
}

static GamesEnvironment fixture(const fs::path& work)
{
    fs::remove_all(work);
    const fs::path home    = work / "home";
    const fs::path root    = home / ".local/share/Steam";
    const fs::path library = work / "second library";
    write(root / "steamapps/libraryfolders.vdf",
          "\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"" + root.string() + "\"\n\t}\n\t\"1\"\n\t{\n\t\t\"path\"\t\t\"" + library.string()
              + "\"\n\t}\n}\n");
    write(root / "steamapps/appmanifest_220.acf", manifest("220", "Half-Life 2", "Half-Life 2"));
    write(root / "steamapps/appmanifest_228980.acf", manifest("228980", "Steamworks Common Redistributables", "Steamworks Shared"));
    write(root / "steamapps/appmanifest_1493710.acf", manifest("1493710", "Proton Experimental", "Proton - Experimental"));
    write(root / "steamapps/common/Proton - Experimental/toolmanifest.vdf", "\"manifest\"\n{\n}\n");
    write(library / "steamapps/appmanifest_620.acf", manifest("620", "Portal 2", "Portal 2"));
    write(root / "config/loginusers.vdf",
          "\"users\"\n{\n\t\"76561197960265729\"\n\t{\n\t\t\"MostRecent\"\t\t\"0\"\n\t}\n\t\"76561197960265730\"\n\t{\n\t\t\"MostRecent\"\t\t\"1\"\n\t}\n}\n");
    write(root / "userdata/1/config/localconfig.vdf", "\"UserLocalConfigStore\"\n{\n}\n");
    write(root / "userdata/2/config/localconfig.vdf", localConfig);
    fs::create_directories(home / ".steam");
    fs::create_directory_symlink(root, home / ".steam/steam");
    write(work / "bin/vkdaedalus-run", "#!/bin/sh\n");
    fs::permissions(work / "bin/vkdaedalus-run", fs::perms::owner_all);
    fs::create_directories(work / "proc");
    GamesEnvironment environment;
    environment.home          = home.string();
    environment.dataHome      = (home / ".local/share").string();
    environment.configHome    = (home / ".config").string();
    environment.searchPath    = (work / "empty").string() + ":" + (work / "bin").string();
    environment.processFolder = (work / "proc").string();
    return environment;
}

static void games(const fs::path& work)
{
    const GamesEnvironment environment = fixture(work);
    const fs::path         file        = fs::path(environment.home) / ".local/share/Steam/userdata/2/config/localconfig.vdf";

    expect(steamAccountFolderOf("76561197960265730") == "2", "an account's folder is its id less Steam's base");
    expect(steamAccountFolderOf("12") .empty() && steamAccountFolderOf("x").empty(), "an id below the base or no number names no folder");

    const Games listed = readGames(environment);
    expect(listed.notes.empty(), "a sound library lists without a note" + (listed.notes.empty() ? "" : ": " + listed.notes.front()));
    expect(listed.games.size() == 2, "the games of both libraries are listed, without the tool and the redistributables: "
                                         + std::to_string(listed.games.size()));
    if (listed.games.size() == 2)
    {
        expect(listed.games[0].key == "steam:220" && listed.games[0].name == "Half-Life 2" && !listed.games[0].on, "Half-Life 2 is off");
        expect(listed.games[1].key == "steam:620" && listed.games[1].name == "Portal 2" && !listed.games[1].on, "Portal 2 is off");
    }

    const GameSwitchResult on = switchGames(environment, {{"steam:220", true}, {"steam:620", true}});
    expect(on.problem.empty() && on.changed.size() == 2, "both games switch on in one write: " + on.problem);
    const std::string written = read(file);
    expect(written.find("\"LaunchOptions\"\t\t\"DXVK_CONFIG=\\\"d3d11.maxTessFactor = 8\\\" vkdaedalus-run %command% -novid\"") != std::string::npos,
           "Half-Life 2 keeps its other options");
    expect(read(file.string() + ".before-vkdaedalus") == localConfig, "Steam's file as it was is kept beside it");
    const Games after = readGames(environment);
    expect(after.games.size() == 2 && after.games[0].on && after.games[1].on, "both games list as on");

    const GameSwitchResult off = switchGames(environment, {{"steam:220", false}});
    expect(off.problem.empty(), "a game switches off: " + off.problem);
    expect(read(file).find("\"LaunchOptions\"\t\t\"DXVK_CONFIG=\\\"d3d11.maxTessFactor = 8\\\" %command% -novid\"") != std::string::npos,
           "switched off, Half-Life 2 has the options it had");

    const std::string      before  = read(file);
    const GameSwitchResult unknown = switchGames(environment, {{"steam:620", false}, {"steam:1493710", true}});
    expect(unknown.problem == "there is no game steam:1493710" && read(file) == before, "a tool is no game, and a refused call writes nothing");

    write(fs::path(environment.home) / ".steam/steam.pid", "4242\n");
    write(fs::path(environment.processFolder) / "4242/comm", "steam\n");
    const GameSwitchResult running = switchGames(environment, {{"steam:620", false}});
    expect(running.problem.find("Steam is running") == 0 && read(file) == before, "while Steam runs nothing is written: " + running.problem);
    const Games whileRunning = readGames(environment);
    expect(whileRunning.games.size() == 2 && whileRunning.games[0].launcherRuns && whileRunning.games[1].launcherRuns, "while Steam runs its games say so");
    write(fs::path(environment.processFolder) / "4242/comm", "bash\n");
    expect(!readGames(environment).games[0].launcherRuns, "with Steam closed they do not");
    expect(switchGames(environment, {{"steam:620", false}}).problem.empty(), "a process of another name with Steam's old id is not Steam");

    GamesEnvironment noRun = environment;
    noRun.searchPath       = (work / "empty").string();
    const GameSwitchResult missing = switchGames(noRun, {{"steam:620", true}});
    expect(missing.problem.find("vkdaedalus-run is in none of the folders of PATH") == 0, "without vkdaedalus-run on PATH no game is switched on");
    expect(switchGames(noRun, {{"steam:220", false}}).problem.empty(), "switching off needs no vkdaedalus-run");

    fs::permissions(file, fs::perms::owner_read);
    const GameSwitchResult readOnly = switchGames(environment, {{"steam:620", true}});
    expect(readOnly.problem == file.string() + " is read-only, so vkDaedalus leaves Steam's file as it is", "a read-only file is left: " + readOnly.problem);
    fs::permissions(file, fs::perms::owner_read | fs::perms::owner_write);

    write(fs::path(environment.home) / ".var/app/com.valvesoftware.Steam/.local/share/Steam/steamapps/libraryfolders.vdf", "\"libraryfolders\"\n{\n}\n");
    const Games both = readGames(environment);
    expect(both.games.size() == 2 && both.notes.size() == 1 && both.notes[0].find("Steam is installed as a Flatpak") == 0,
           "a sandboxed Steam is named and its games are not listed");
}

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::printf("usage: steam-games-test <work folder>\n");
        return 2;
    }
    fileRules();
    games(argv[1]);
    if (failures == 0)
        std::printf("steam games: all cases passed\n");
    return failures == 0 ? 0 : 1;
}
