#include "../overlay_settings.hpp"
#include "../profiles_model.hpp"
#include "made_up_library.hpp"

#include <QCoreApplication>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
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
    const MadeUpLibrary library(fs::absolute(argv[1]));
    const fs::path&     work        = library.work;
    const fs::path&     config      = library.config;
    const fs::path&     localConfig = library.localConfig;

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

    expect(profiles.nameIn(url(work / "out/evening.vkdaedalus-profile")) == "evening" && profiles.nameIn(url(exported)) == "cinematic 2",
           "the file's name without its ending is the name offered, with a number when a profile has it");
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

    GamesModel games(library.environment());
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

    const QString auroraKey = games.data(games.index(0), GamesModel::KeyRole).toString();
    int           resets    = 0;
    int           updates   = 0;
    QObject::connect(&games, &GamesModel::modelReset, [&resets] { resets++; });
    QObject::connect(&games, &GamesModel::dataChanged, [&updates] { updates++; });
    expect(games.canSwitchOn() == 2 && games.canSwitchOff() == 0 && games.everOn(), "two games can be switched on, none off, and one ran with the layer before");
    games.switchGames({auroraKey}, true);
    expect(resets == 0 && updates == 1, "a switched game changes its row and leaves the list where it was scrolled to");
    expect(games.canSwitchOn() == 1 && games.canSwitchOff() == 1, "then one of each");
    expect(games.problem().isEmpty() && games.data(games.index(0), GamesModel::OnRole).toBool()
               && read(localConfig).find("\"LaunchOptions\"\t\t\"vkdaedalus-run %command%\"") != std::string::npos,
           "a game is switched on in Steam's file: " + games.problem().toStdString());
    games.switchGames({"vkcube"}, true);
    expect(!games.problem().isEmpty() && read(localConfig).find("1003") == std::string::npos, "a program that is no game has no switch, and the application says so");
    games.forgetProblem();

    QStringList everyKey;
    bool        everyOn = false;
    QObject::connect(&games, &GamesModel::everySwitched, [&](const QStringList& keys, bool on) {
        everyKey = keys;
        everyOn  = on;
    });
    games.switchEvery(true);
    expect(everyOn && everyKey.size() == 1 && !everyKey.contains(auroraKey) && games.canSwitchOn() == 0 && games.canSwitchOff() == 2,
           "switching all on names the games it switched, without the one that was on");
    games.switchGames(everyKey, !everyOn);
    expect(games.canSwitchOn() == 1 && games.data(games.index(0), GamesModel::OnRole).toBool(), "undoing it leaves the game that was on before");

    games.setSearch("  DRIFT ");
    expect(games.rowCount() == 1 && games.data(games.index(0), GamesModel::KeyRole).toString() == auroraKey && games.gamesFound() && games.canSwitchOn() == 1,
           "a search finds a game by a part of its name in any case and leaves what can be switched");
    games.setSearch("cube");
    expect(games.rowCount() == 1 && games.data(games.index(0), GamesModel::NameRole) == "vkcube", "and a program by its own name");
    games.setSearch("aurora.x86");
    expect(games.rowCount() == 1 && games.data(games.index(0), GamesModel::KeyRole).toString() == auroraKey, "and a game by the program it ran as");
    games.setSearch("nothing like it");
    expect(games.rowCount() == 0 && games.gamesFound(), "a search that finds nothing is told from a library without games");
    games.setSearch("");
    expect(games.rowCount() == 3, "no search lists everything again");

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

    const fs::path  settingsFile = config / "settings.conf";
    OverlaySettings overlay;
    const auto      offers = [&](const char* key) {
        const QVariantList choices = overlay.keyChoices();
        return std::ranges::any_of(choices, [&](const QVariant& offered) { return offered.toMap().value("value") == QString::fromLatin1(key); });
    };
    expect(overlay.key() == "End" && offers("End") && offers("F1") && !offers("Home") && !offers("F8"), "the overlay's key is offered from the keys no other action has");
    int told = 0;
    QObject::connect(&overlay, &OverlaySettings::changed, [&told] { ++told; });
    write(settingsFile, "overlayKey = KP_Add\ntoggleKey = F1\nhud = true\nhudItems = slowest\npalette = steel\naccent = 112233\n");
    fs::last_write_time(settingsFile, fs::file_time_type::clock::now() + std::chrono::seconds(5));
    overlay.readAgain();
    expect(told == 1 && overlay.colours() == "steel" && overlay.ownAccent() && overlay.accent() == QColor(0x11, 0x22, 0x33), "what a game saved is read again");
    expect(offers("KP_Add") && !offers("F1") && offers("Home"), "a key that is not in the list is offered while it is the one in use");
    expect(overlay.hudChoices().last().toMap().value("text") == "Custom" && overlay.hudChoices().last().toMap().value("value") == overlay.hud(), "HUD figures picked one by one are named Custom");
    overlay.readAgain();
    expect(told == 1, "nothing is announced while nothing changed");
    write(settingsFile, "overlayKey = Home\ntoggleKey = Home\n");
    fs::last_write_time(settingsFile, fs::file_time_type::clock::now() + std::chrono::seconds(10));
    overlay.readAgain();
    expect(offers("Home"), "the key in use is offered though another action has it too");
    write(settingsFile, "overlayKey = KP_Add\ntoggleKey = F1\nhud = true\nhudItems = slowest\n");
    fs::last_write_time(settingsFile, fs::file_time_type::clock::now() + std::chrono::seconds(15));
    overlay.readAgain();
    overlay.setKey("Prior");
    overlay.setAccent(QColor(0xab, 0xcd, 0xef));
    expect(overlay.keyShown() == "Page Up" && read(settingsFile).find("overlayKey = Prior\n") != std::string::npos && read(settingsFile).find("accent = abcdef\n") != std::string::npos
               && read(settingsFile).find("toggleKey = F1\n") != std::string::npos && overlay.problem().isEmpty(),
           "a choice is saved beside what the game saved");
    fs::remove(settingsFile);
    fs::create_directory(settingsFile);
    write(settingsFile / "in the way", "");
    overlay.setHud("");
    expect(!overlay.problem().isEmpty(), "settings that cannot be saved are said");

    if (failures == 0)
        std::printf("app models: all cases passed\n");
    return failures == 0 ? 0 : 1;
}
