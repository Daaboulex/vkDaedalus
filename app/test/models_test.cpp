#include "../games_model.hpp"
#include "../profiles_model.hpp"

#include <QCoreApplication>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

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
    std::ofstream(path, std::ios::binary) << text;
}

static std::string read(const fs::path& path)
{
    std::ostringstream text;
    text << std::ifstream(path, std::ios::binary).rdbuf();
    return text.str();
}

static QUrl url(const fs::path& path)
{
    return QUrl::fromLocalFile(QString::fromStdString(path.string()));
}

static QVariantList programsOf(const GamesModel& games, int row)
{
    return games.data(games.index(row), GamesModel::ProgramsRole).toList();
}

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::printf("usage: models-test <work folder>\n");
        return 2;
    }
    const fs::path work = fs::absolute(argv[1]);
    fs::remove_all(work);
    const fs::path home   = work / "home";
    const fs::path config = home / ".config/vkdaedalus";
    const fs::path state  = home / ".local/state";
    const fs::path steam  = home / ".local/share/Steam";
    setenv("HOME", home.c_str(), 1);
    setenv("XDG_CONFIG_HOME", (home / ".config").c_str(), 1);
    setenv("XDG_STATE_HOME", state.c_str(), 1);
    setenv("VKDAEDALUS_LOG_LEVEL", "none", 1);

    write(config / "profiles/default.conf", "effects = cas\n");
    write(config / "profiles/cinematic.conf",
          "gpus = 10de:21c4\n\n# Bloom\nBloom = /home/someone/Shaders/Bloom.fx\nBloom.fBloomThreshold = 0.800000\n\n# Grain.2\nGrain.2 = /home/someone/Shaders/FilmGrain.fx\n\n"
          "effects = cas:Bloom:Grain.2\n");
    write(config / "reshade/Shaders/Bloom.fx", "technique Bloom { }\n");
    write(config / "configs/aurora.x86_64.conf", "");
    write(config / "configs/vkcube.conf", "");
    write(config / "configs/.active_profiles", "aurora.x86_64=cinematic\n");
    write(state / "vkdaedalus/runs/aurora.x86_64.conf", "window = xwayland\ngame = steam:1001\n");
    write(state / "vkdaedalus/runs/vkcube.conf", "window = x11\n");

    write(steam / "steamapps/libraryfolders.vdf", "\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"" + steam.string() + "\"\n\t}\n}\n");
    write(steam / "steamapps/appmanifest_1001.acf", "\"AppState\"\n{\n\t\"appid\"\t\t\"1001\"\n\t\"name\"\t\t\"Aurora Drift\"\n\t\"installdir\"\t\t\"Aurora Drift\"\n}\n");
    write(steam / "steamapps/appmanifest_1003.acf", "\"AppState\"\n{\n\t\"appid\"\t\t\"1003\"\n\t\"name\"\t\t\"Nightline\"\n\t\"installdir\"\t\t\"Nightline\"\n}\n");
    write(steam / "config/loginusers.vdf", "\"users\"\n{\n\t\"76561197960265735\"\n\t{\n\t\t\"MostRecent\"\t\t\"1\"\n\t}\n}\n");
    const fs::path localConfig = steam / "userdata/7/config/localconfig.vdf";
    write(localConfig, "\"UserLocalConfigStore\"\n{\n\t\"Software\"\n\t{\n\t\t\"Valve\"\n\t\t{\n\t\t\t\"Steam\"\n\t\t\t{\n\t\t\t\t\"apps\"\n\t\t\t\t{\n\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n}\n");
    fs::create_directories(home / ".steam");
    fs::create_directory_symlink(steam, home / ".steam/steam");
    write(home / "bin/vkdaedalus-run", "#!/bin/sh\n");
    fs::permissions(home / "bin/vkdaedalus-run", fs::perms::owner_all);

    QCoreApplication application(argc, argv);

    ProfilesModel profiles;
    expect(profiles.names() == QStringList({"default", "cinematic"}), "the profiles are listed, default first: " + profiles.names().join(",").toStdString());

    const fs::path exported = work / "out/cinematic.vkdaedalus-profile";
    fs::create_directories(exported.parent_path());
    expect(profiles.share("cinematic", url(exported)).isEmpty(), "a profile is exported");
    const std::string shared = read(exported);
    expect(shared.find("gpus") == std::string::npos && shared.find("/home") == std::string::npos && shared.find("Bloom = Bloom.fx\n") != std::string::npos
               && shared.find("Bloom.fBloomThreshold = 0.800000\n") != std::string::npos,
           "the exported file holds the values and nothing of the machine");
    expect(profiles.note() == "Exported cinematic. Whoever gets it needs these files: Bloom.fx, FilmGrain.fx.", "the export names the files it needs: " + profiles.note().toStdString());
    expect(read(config / "profiles/cinematic.conf").find("gpus = 10de:21c4\n") != std::string::npos, "exporting leaves the profile as it was");

    expect(profiles.nameIn(url(exported)) == "cinematic", "the file's name without its ending is the name offered");
    expect(profiles.receive(url(exported), "cinematic") == "'cinematic' already exists", "a profile that exists is not replaced");
    expect(!profiles.receive(url(exported), "a/b").isEmpty() && !fs::exists(config / "profiles/a"), "a name that is none is refused");
    expect(profiles.receive(url(exported), "from a friend").isEmpty(), "a profile is imported under a new name");
    const std::string received = read(config / "profiles/from a friend.conf");
    expect(received.find("Bloom = " + (config / "reshade/Shaders/Bloom.fx").string() + "\n") != std::string::npos, "its effect names the file in this machine's shader folder");
    expect(received.find("Grain.2 = FilmGrain.fx\n") != std::string::npos && received.find("effects = cas:Bloom:Grain.2\n") != std::string::npos,
           "an effect whose file is not here keeps its name, and the chain is kept");
    expect(profiles.note() == "Imported from a friend. These files it names are not in your shader folders: FilmGrain.fx.", "the import names what is missing: " + profiles.note().toStdString());
    expect(profiles.names().contains("from a friend"), "the imported profile is listed");
    profiles.forgetNote();
    expect(profiles.note().isEmpty(), "a note read is forgotten");

    write(work / "out/binary.vkdaedalus-profile", std::string("effects = cas\n\0more", 19));
    expect(profiles.receive(url(work / "out/binary.vkdaedalus-profile"), "binary").contains("no text file") && !fs::exists(config / "profiles/binary.conf"),
           "a file that is no text is refused and nothing is made");
    write(work / "out/huge.vkdaedalus-profile", std::string(2 * 1024 * 1024, 'a'));
    expect(profiles.receive(url(work / "out/huge.vkdaedalus-profile"), "huge").contains("larger than any profile") && !fs::exists(config / "profiles/huge.conf"),
           "a file larger than any profile is refused");
    expect(!profiles.receive(url(work / "out/none.vkdaedalus-profile"), "none here").isEmpty(), "a file that is not there is refused");

    vkBasalt::GamesEnvironment environment;
    environment.home          = home.string();
    environment.dataHome      = (home / ".local/share").string();
    environment.configHome    = (home / ".config").string();
    environment.searchPath    = (home / "bin").string();
    environment.processFolder = (work / "proc").string();
    GamesModel games(environment);
    expect(games.rowCount() == 3, "two games and the one program no game ran as: " + std::to_string(games.rowCount()));
    if (games.rowCount() != 3)
        return 1;
    expect(games.data(games.index(0), GamesModel::NameRole) == "Aurora Drift" && games.data(games.index(0), GamesModel::IsGameRole).toBool()
               && !games.data(games.index(0), GamesModel::OnRole).toBool(),
           "a game is listed, off");
    const QVariantMap aurora = programsOf(games, 0).value(0).toMap();
    expect(programsOf(games, 0).size() == 1 && aurora["name"] == "aurora.x86_64" && aurora["window"] == "xwayland" && aurora["profile"] == "cinematic",
           "the game has the program it ran as, its window system and its profile");
    expect(programsOf(games, 1).isEmpty(), "a game that never ran has no program");
    const QVariantMap cube = programsOf(games, 2).value(0).toMap();
    expect(!games.data(games.index(2), GamesModel::IsGameRole).toBool() && games.data(games.index(2), GamesModel::NameRole) == "vkcube" && cube["window"] == "x11"
               && cube["profile"] == "default",
           "a program no launcher started is listed by its name");

    games.switchGame(0, true);
    expect(games.problem().isEmpty() && games.data(games.index(0), GamesModel::OnRole).toBool()
               && read(localConfig).find("\"LaunchOptions\"\t\t\"vkdaedalus-run %command%\"") != std::string::npos,
           "a game is switched on in Steam's file: " + games.problem().toStdString());
    games.switchGame(2, true);
    expect(games.problem().isEmpty() && read(localConfig).find("1003") == std::string::npos, "switching a program that is no game changes nothing");

    int profileRuns = 0;
    QObject::connect(&games, &GamesModel::profileRun, [&profileRuns] { profileRuns++; });
    games.runProfile("vkcube", "from a friend");
    expect(profileRuns == 1 && programsOf(games, 2).value(0).toMap()["profile"] == "from a friend"
               && read(config / "configs/.active_profiles").find("vkcube=from a friend") != std::string::npos,
           "a program is given a profile, the file says so and the row shows it");
    games.runProfile("aurora.x86_64", "none");
    expect(programsOf(games, 0).value(0).toMap()["profile"] == "none", "a program is set to none");

    int changes = 0;
    QObject::connect(&profiles, &ProfilesModel::changed, [&changes] { changes++; });
    expect(profiles.rename("from a friend", "borrowed").isEmpty() && changes == 1, "renaming a profile says the profiles changed");
    games.list();
    expect(programsOf(games, 2).value(0).toMap()["profile"] == "borrowed", "the program follows its renamed profile");

    if (failures == 0)
        std::printf("app models: all cases passed\n");
    return failures == 0 ? 0 : 1;
}
