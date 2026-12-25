#include "../src/started_command.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

using namespace vkBasalt;
namespace fs = std::filesystem;

static int failures = 0;

static void expect(const std::string& got, const std::string& want, const std::string& what)
{
    if (got != want)
    {
        std::printf("FAIL %s: got [%s], want [%s]\n", what.c_str(), got.c_str(), want.c_str());
        failures++;
    }
}

static std::string file(const fs::path& path)
{
    fs::create_directories(path.parent_path());
    std::ofstream(path) << "#!/bin/sh\n";
    fs::permissions(path, fs::perms::owner_exec, fs::perm_options::add);
    return path.string();
}

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::printf("usage: started-command-test <work folder>\n");
        return 2;
    }
    const fs::path work = fs::absolute(argv[1]);
    fs::remove_all(work);
    const std::string start   = file(work / "Aurora Drift/start.sh");
    const std::string game    = file(work / "Aurora Drift/Aurora.exe");
    const std::string wrapper = file(work / "bin/gamemoderun");
    const std::string emulator = file(work / "bin/retroarch");
    const std::string rom      = file(work / "roms/drift.sfc");
    std::ofstream(fs::path(file(work / "notes/readme")).parent_path() / "retroarch") << "a note named like the program\n";
    const std::string path     = "/nowhere::" + (work / "notes").string() + ":" + (work / "bin").string();
    fs::current_path(work / "Aurora Drift");

    expect(executableNamedBy("./start.sh", path), start, "a program named from the working folder has its whole path");
    expect(executableNamedBy("../Aurora Drift/./start.sh", path), start, "whichever way it is written");
    expect(executableNamedBy("retroarch", path), emulator, "a bare name is found in PATH");
    expect(executableNamedBy("Aurora.exe", path), game, "a bare Windows program is found in the working folder");
    expect(executableNamedBy("start.sh", path), "start.sh", "a bare native name is not looked for there, as no shell would");
    expect(executableNamedBy("Z:\\games\\Aurora.exe", path), "Z:\\games\\Aurora.exe", "a Windows path is left as it is");
    expect(executableNamedBy("/games/gone.exe", path), "/games/gone.exe", "and so is a file that is not there");
    expect(executableNamedBy("", path), "", "nothing names nothing");

    expect(filesNamedBy({"./start.sh"}, "./start.sh", path), start, "a script is told by its path");
    expect(filesNamedBy({"gamemoderun", "./start.sh", "--token=secret", "secret"}, "gamemoderun", path), wrapper + " " + start,
           "two games behind one wrapper differ, and what is no file is not kept");
    expect(filesNamedBy({"retroarch", "-L", "/cores/none.so", rom}, "retroarch", path), emulator + " " + rom, "two games of one emulator differ by their files");
    expect(filesNamedBy({"/steam/proton", "waitforexitandrun", game, "-AUTH_PASSWORD=secret"}, game, path), game, "a Windows game is told by its program, whatever runs it");
    expect(filesNamedBy({wrapper, "--", "./start.sh"}, "./start.sh", path), start, "what stands before the last -- is not the game's");
    expect(filesNamedBy({}, "", path), "", "an empty command names no file");

    if (failures == 0)
        std::printf("started command: all cases passed\n");
    return failures == 0 ? 0 : 1;
}
