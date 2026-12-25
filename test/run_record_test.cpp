#include "../src/run_record.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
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

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::printf("usage: run-record-test <work folder>\n");
        return 2;
    }
    const fs::path work = argv[1];
    fs::remove_all(work);

    expect(windowSystemOf(true, false) == WindowSystem::Wayland, "a Wayland surface is a Wayland window");
    expect(windowSystemOf(true, true) == WindowSystem::Wayland, "a Wayland surface is a Wayland window whatever X server runs beside it");
    expect(windowSystemOf(false, true) == WindowSystem::XWayland, "an X11 surface on Xwayland is an XWayland window");
    expect(windowSystemOf(false, false) == WindowSystem::X11, "an X11 surface on another X server is an X11 window");

    expect(xServerIsXwayland(true, {}), "the XWAYLAND extension names Xwayland");
    expect(xServerIsXwayland(false, {"Virtual core pointer", "xwayland-pointer:11"}), "an input device Xwayland makes names Xwayland");
    expect(!xServerIsXwayland(false, {"Virtual core pointer", "Virtual core XTEST keyboard", "USB Keyboard"}), "an X server with neither is not Xwayland");
    expect(!xServerIsXwayland(false, {"my xwayland-pointer"}), "the device name must start as Xwayland's do");
    expect(!xServerIsXwayland(false, {}), "no device and no extension is not Xwayland");

    expect(steamGameKeyFrom("3241660") == "steam:3241660", "a Steam app id names the game");
    expect(steamGameKeyFrom(nullptr).empty() && steamGameKeyFrom("").empty(), "no app id names no game");
    expect(steamGameKeyFrom("0").empty(), "the 0 Steam gives a shortcut names no game");
    expect(steamGameKeyFrom("12a").empty() && steamGameKeyFrom("-3").empty() && steamGameKeyFrom("12345678901").empty(), "what is no app id names no game");

    for (const WindowSystem window : {WindowSystem::Wayland, WindowSystem::XWayland, WindowSystem::X11})
    {
        RunRecord record{"game.exe", window, "steam:220"};
        const std::optional<RunRecord> back = runRecordFrom("game.exe", runRecordText(record));
        expect(back && back->window == window && back->game == "steam:220" && back->program == "game.exe",
               "a record of " + windowSystemName(window) + " reads back");
    }
    expect(runRecordText({"vkcube", WindowSystem::XWayland, ""}) == "window = xwayland\n", "a program no launcher started records no game");
    expect(!runRecordFrom("a", "game = steam:220\n"), "a record without a window system is none");
    expect(!runRecordFrom("a", "window = mir\n"), "a window system it does not know is none");
    const std::optional<RunRecord> loose = runRecordFrom("a", "other = 1\r\n  window =  wayland \r\n");
    expect(loose && loose->window == WindowSystem::Wayland && loose->game.empty(), "unknown lines and blanks are passed over");

    const std::string folder = runRecordsFolder((work / "state").string());
    expect(folder == (work / "state/runs").string() && runRecordsFolder("").empty(), "the records sit in runs under the state folder");
    std::string problem;
    expect(writeRunRecord(folder, {"hl2_linux", WindowSystem::XWayland, "steam:220"}, problem), "a record is written: " + problem);
    expect(writeRunRecord(folder, {"REPO.exe", WindowSystem::Wayland, "steam:3241660"}, problem), "a second one: " + problem);
    const fs::path file = fs::path(folder) / "hl2_linux.conf";
    const auto     then = fs::last_write_time(file);
    fs::last_write_time(file, then - std::chrono::hours(1));
    const auto older = fs::last_write_time(file);
    expect(writeRunRecord(folder, {"hl2_linux", WindowSystem::XWayland, "steam:220"}, problem) && fs::last_write_time(file) == older,
           "the same run again writes nothing");
    expect(writeRunRecord(folder, {"hl2_linux", WindowSystem::Wayland, "steam:220"}, problem) && fs::last_write_time(file) != older,
           "a run on another window system replaces the record");
    expect(!writeRunRecord(folder, {"../escape", WindowSystem::X11, ""}, problem) && !fs::exists(work / "state/escape.conf"),
           "a program name with a folder in it is not written");
    expect(!writeRunRecord("", {"a", WindowSystem::X11, ""}, problem), "without a state folder nothing is written");

    std::ofstream(fs::path(folder) / "broken.conf") << "window = \n";
    std::ofstream(fs::path(folder) / ".hidden.conf") << "window = x11\n";
    std::ofstream(fs::path(folder) / "note.txt") << "window = x11\n";
    const std::vector<RunRecord> records = readRunRecords(folder);
    expect(records.size() == 2, "the two sound records are read, the broken, hidden and foreign files passed over: " + std::to_string(records.size()));
    if (records.size() == 2)
    {
        expect(records[0].program == "REPO.exe" && records[0].window == WindowSystem::Wayland && records[0].game == "steam:3241660", "REPO.exe reads back");
        expect(records[1].program == "hl2_linux" && records[1].window == WindowSystem::Wayland && records[1].game == "steam:220", "hl2_linux reads back");
    }
    expect(readRunRecords((work / "nowhere").string()).empty(), "a folder that is not there holds no records");

    if (failures == 0)
        std::printf("run record: all cases passed\n");
    return failures == 0 ? 0 : 1;
}
