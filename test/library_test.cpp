#include "../src/launchers/library.hpp"

#include <cstdio>
#include <string>

using namespace vkBasalt;

static int failures = 0;

static void expect(bool ok, const std::string& what)
{
    if (!ok)
    {
        std::printf("FAIL %s\n", what.c_str());
        failures++;
    }
}

static Game game(const std::string& key, const std::string& name)
{
    Game made;
    made.key        = key;
    made.launcher   = "Steam";
    made.name       = name;
    made.recordedAs = key;
    return made;
}

int main()
{
    const std::map<std::string, std::string> profiles = profileOfEachProgram({{"cinematic", {"hl2_linux", "portal2"}}, {"none", {"gamescope"}}});
    expect(profiles.size() == 3 && profiles.at("hl2_linux") == "cinematic" && profiles.at("portal2") == "cinematic" && profiles.at("gamescope") == "none",
           "each program of each profile runs that profile");

    const std::vector<Game>      games   = {game("steam:220", "Half-Life 2"), game("steam:620", "Portal 2"), game("steam:400", "Portal")};
    const std::vector<RunRecord> records = {
        {"hl2_linux", WindowSystem::XWayland, "steam:220"}, {"launcher.exe", WindowSystem::XWayland, "steam:620"}, {"portal2", WindowSystem::Wayland, "steam:620"},
        {"vkcube", WindowSystem::X11, ""},                  {"gone.exe", WindowSystem::Wayland, "steam:999"},
        {"store.exe", std::nullopt, "steam:620", "", true},
    };
    const std::vector<LibraryRow> rows = libraryRows(games, records, profiles, "default", "none");

    expect(rows.size() == 6, "three games, then the three programs no listed game ran as: " + std::to_string(rows.size()));
    if (rows.size() != 6)
        return 1;

    expect(rows[0].game && rows[0].game->key == "steam:220" && rows[0].programs.size() == 1 && rows[0].programs[0].name == "hl2_linux"
               && rows[0].programs[0].window == WindowSystem::XWayland && rows[0].programs[0].profile == "cinematic",
           "a game gets the program that recorded its key, with its window system and its profile");
    expect(rows[1].game && rows[1].game->key == "steam:620" && rows[1].programs.size() == 3 && rows[1].programs[0].name == "launcher.exe"
               && rows[1].programs[0].profile == "default" && rows[1].programs[1].name == "portal2" && rows[1].programs[1].window == WindowSystem::Wayland
               && rows[1].programs[1].profile == "cinematic",
           "a game two programs ran as gets both in name order, and a program with no profile set runs the given one");
    expect(rows[1].programs.size() == 3 && rows[1].programs[2].name == "store.exe" && rows[1].programs[2].leftOut && !rows[1].programs[2].window
               && rows[1].programs[2].profile == "none" && !rows[1].programs[1].leftOut,
           "a program the layer left out stands under its game and runs none");
    const std::vector<LibraryRow> chosen = libraryRows(games, records, {{"store.exe", "default"}}, "default", "none");
    expect(chosen[1].programs[2].profile == "default", "until it is given a profile");
    expect(rows[2].game && rows[2].game->key == "steam:400" && rows[2].programs.empty(), "a game that never ran with the layer has no program");

    expect(!rows[3].game && rows[3].programs.size() == 1 && rows[3].programs[0].name == "gamescope" && !rows[3].programs[0].window
               && rows[3].programs[0].profile == "none",
           "a program with a profile and no record is listed without a window system");
    expect(!rows[4].game && rows[4].programs[0].name == "gone.exe" && rows[4].programs[0].window == WindowSystem::Wayland,
           "a program whose game is no longer listed is listed by itself");
    expect(!rows[5].game && rows[5].programs[0].name == "vkcube" && rows[5].programs[0].window == WindowSystem::X11 && rows[5].programs[0].profile == "default",
           "a program no launcher started is listed by itself");

    expect(libraryRows({}, {}, {}, "default", "none").empty(), "nothing known lists nothing");

    if (failures == 0)
        std::printf("library: all cases passed\n");
    return failures == 0 ? 0 : 1;
}
