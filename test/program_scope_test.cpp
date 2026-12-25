#include "program_scope.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include <sys/wait.h>
#include <unistd.h>

using namespace vkBasalt;

static int failures = 0;

static void expect(bool condition, const char* what)
{
    if (condition)
        return;
    std::printf("FAIL: %s\n", what);
    failures++;
}

static std::filesystem::path loaderIn(const std::filesystem::path& work)
{
    return work / "wine64-preloader";
}

static std::string answerOfAWineProgram(const std::filesystem::path& work, const std::string& program)
{
    namespace fs = std::filesystem;
    const fs::path loader = loaderIn(work);
    const fs::path file   = work / "prefix/drive_c" / program;
    const fs::path answer = work / "answer";
    fs::create_directories(file.parent_path());
    std::ofstream(file) << "MZ";
    const pid_t child = fork();
    if (child == 0)
    {
        setenv("VKDAEDALUS_RUN_PROGRAM", "Game.exe", 1);
        setenv("VKDAEDALUS_RUN_EXECUTABLE", (work / "prefix/drive_c/Game/Game.exe").c_str(), 1);
        execl(loader.c_str(), file.c_str(), "--scope", answer.c_str(), nullptr);
        _exit(3);
    }
    int status = 0;
    waitpid(child, &status, 0);
    std::string said;
    std::getline(std::ifstream(answer) >> std::ws, said);
    fs::remove(answer);
    return said;
}

int main(int argc, char** argv)
{
    if (argc == 3 && std::string(argv[1]) == "--scope")
    {
        std::ofstream(argv[2]) << (!programBypassed() ? "the game" : leftOutOfTheGame() ? "left out" : "a helper") << "\n";
        return 0;
    }
    if (argc != 2)
    {
        std::printf("usage: program-scope-test <config folder>\n");
        return 2;
    }
    const std::string peak = "/games/steamapps/common/PEAK";
    const std::string halo = "/games/steamapps/common/Halo The Master Chief Collection";
    const std::string system32 = "/games/steamapps/compatdata/3527290/pfx/drive_c/windows/system32";

    const std::string store    = "/prefix/drive_c/Program Files/Store";
    const NamedGame   named    = {"PEAK.exe", "PEAK.exe", peak};
    const NamedGame   script   = {"start.sh", "start.sh", "/games/Aurora"};

    expect(partOfTheGame({"PEAK.exe", peak}, named), "the program vkdaedalus-run named is the game");
    expect(partOfTheGame({"peak.EXE", ""}, {"PEAK.exe", "PEAK.exe", ""}), "a Windows program's name matches in any case");
    expect(partOfTheGame({"MCC-Win64-Shipping.exe", halo}, {"mcclauncher.exe", "mcclauncher.exe", halo}), "a game the launcher starts from its own folder is the game");
    expect(!partOfTheGame({"explorer.exe", system32, true}, named), "Wine's explorer.exe is not the game");
    expect(!partOfTheGame({"xalia.exe", system32, true}, named), "Wine's xalia.exe is not the game");
    expect(!partOfTheGame({"python3.13", ""}, named), "Proton's python script is not the game");
    expect(!partOfTheGame({"wine64-preloader", "", true}, named), "a Wine loader running no program is not the game");
    expect(!partOfTheGame({"other.exe", ""}, {"PEAK.exe", "PEAK.exe", ""}), "two programs with no game folder are not one game");
    expect(!partOfTheGame({"Store.exe", store}, named), "a store the game opens is not the game");
    expect(partOfTheGame({"Store.exe", store, false, true}, named), "unless it was given a profile");
    expect(partOfTheGame({"Overwatch.exe", store}, {"Overwatch.exe", "Battle.net.exe", peak}), "the program that drew the last time is the game");
    expect(partOfTheGame({"Battle.net.exe", peak}, {"Overwatch.exe", "Battle.net.exe", ""}), "and so is the one the command names");

    expect(partOfTheGame({"aurora.x86_64", "/games/Aurora/data"}, script), "what a script starts from another folder is the game");
    expect(partOfTheGame({"vkcube", ""}, script), "and so is a program of the system it starts");
    expect(partOfTheGame({".retroarch-wrapped", ""}, {"retroarch", "retroarch", ""}), "a wrapper's program is the game");
    expect(partOfTheGame({"Aurora.exe", "/games/Aurora/windows"}, script), "a Windows program a script starts is the game");
    expect(!partOfTheGame({"explorer.exe", system32, true}, script), "Wine's own programs are not, whatever started them");
    expect(!partOfTheGame({"python3.13", ""}, {"Aurora.exe", "Aurora.exe", ""}), "a native program beside a Windows game is not the game");
    expect(partOfTheGame({"vkcube", ""}, {}), "without vkdaedalus-run every program keeps the layer");

    const std::filesystem::path work = std::filesystem::absolute(argv[1]);
    std::filesystem::remove_all(work);
    std::filesystem::create_directories(work);
    // why: written once, since any process that reads a program's memory keeps its file busy after the program ended
    std::filesystem::copy_file("/proc/self/exe", loaderIn(work));
    setenv("XDG_CONFIG_HOME", work.c_str(), 1);
    expect(answerOfAWineProgram(work, "Game/Game.exe") == "the game", "the Windows program vkdaedalus-run named runs with the layer");
    expect(answerOfAWineProgram(work, "Game/bin/x64/Shipping.exe") == "the game", "so does another one of its folder");
    expect(answerOfAWineProgram(work, "Store/Store.exe") == "left out", "one of another folder is left out, which the application can change");
    expect(answerOfAWineProgram(work, "windows/system32/explorer.exe") == "a helper", "one of Wine's own is a helper, which it never lists");
    setenv("VKDAEDALUS_RUN_PROGRAM", "another-game.exe", 1);
    unsetenv("VKDAEDALUS_RUN_EXECUTABLE");
    expect(programBypassed(), "a program vkdaedalus-run did not name stays out of the layer");

    if (failures != 0)
        return 1;
    std::printf("program-scope: every check passed\n");
    return 0;
}
