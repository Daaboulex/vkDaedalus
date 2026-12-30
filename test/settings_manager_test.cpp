#include "settings_manager.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace vkBasalt;
namespace fs = std::filesystem;

namespace
{
    int failures = 0;

    void expect(bool holds, const char* what)
    {
        if (holds)
            return;
        std::printf("FAIL: %s\n", what);
        failures++;
    }

    fs::path settingsFile()
    {
        return fs::path(ConfigSerializer::getBaseConfigDir()) / "settings.conf";
    }

    SettingsManager startedGame()
    {
        SettingsManager game;
        game.initialize();
        return game;
    }

    void saveLaterThanBefore(SettingsManager& game)
    {
        static fs::file_time_type written = fs::file_time_type::clock::now();
        written += std::chrono::seconds(1);
        expect(game.save(), "a game saves its settings");
        fs::last_write_time(settingsFile(), written);
    }

    std::vector<std::string> settingsLines()
    {
        std::vector<std::string> lines;
        std::ifstream            file(settingsFile());
        for (std::string line; std::getline(file, line);)
            if (line.find(" = ") != std::string::npos)
                lines.push_back(line);
        return lines;
    }

    void changeEverySetting(SettingsManager& game)
    {
        const VkBasaltSettings now = game.getSettings();
        game.setMaxEffects(now.maxEffects + 1);
        game.setToggleKey("F1");
        game.setReloadKey("F2");
        game.setOverlayKey("F3");
        game.setPreviewKey("F4");
        game.setFrameGenerationKey("F5");
        game.setOverlayOpacityPercent(now.overlayOpacityPercent + 1);
        game.setOverlaySizePercent(150);
        game.setSdrWhiteNits(now.overlaySdrWhiteNits + 1);
        game.setEnableOnLaunch(!now.enableOnLaunch);
        game.setDepthCapture(!now.depthCapture);
        game.setAutoApply(!now.autoApply);
        game.setAutoApplyDelayMs(now.autoApplyDelayMs + 50);
        game.setEffectGpuTiming(!now.effectGpuTiming);
        game.setLiveReshadeUniforms(!now.liveReshadeUniforms);
        game.setLaunchNotice(LaunchNotice::Never);
        game.setHud(!now.hud);
        game.setHudItems("fps,frametime");
        game.setPalette("blue");
        game.setAccent("2ecc71");
        game.setLogLevel("warn");
    }
}

int main(int argc, char** argv)
{
    if (argc < 2)
        return 1;
    const fs::path home = argv[1];
    fs::remove_all(home);
    fs::create_directories(home);
    setenv("HOME", home.c_str(), 1);
    setenv("XDG_CONFIG_HOME", (home / "config").c_str(), 1);
    setenv("XDG_DATA_HOME", (home / "data").c_str(), 1);

    {
        SettingsManager first = startedGame(), second = startedGame();
        first.setPalette("steel");
        saveLaterThanBefore(first);
        second.setHud(true);
        saveLaterThanBefore(second);
        const VkBasaltSettings both = ConfigSerializer::loadSettings();
        expect(both.palette == "steel" && both.hud, "two games that run at once and each save a setting keep both");
        expect(second.getPalette() == "steel", "a game that saves takes over what the other saved before it");
    }
    {
        expect(ConfigSerializer::saveSettings(VkBasaltSettings{}), "the settings save as they are by default");
        const std::vector<std::string> before = settingsLines();
        SettingsManager                game   = startedGame();
        changeEverySetting(game);
        saveLaterThanBefore(game);
        const std::vector<std::string> after = settingsLines();
        expect(!before.empty(), "settings.conf holds the settings as they are by default");
        for (const std::string& line : before)
            expect(std::find(after.begin(), after.end(), line) == after.end(), ("a game changed every setting and saved, yet settings.conf still says " + line).c_str());
    }
    {
        SettingsManager running = startedGame(), other = startedGame();
        changeEverySetting(other);
        saveLaterThanBefore(other);
        VkBasaltSettings want = other.getSettings();
        expect(ConfigSerializer::loadSettings() == want, "every setting a game changes reaches settings.conf");

        const VkBasaltSettings atStart = running.getSettings();
        expect(running.takeOutsideChange(), "a running game notices settings another program saved");
        VkBasaltSettings taken    = want;
        taken.maxEffects          = atStart.maxEffects;
        taken.enableOnLaunch      = atStart.enableOnLaunch;
        taken.depthCapture        = atStart.depthCapture;
        taken.effectGpuTiming     = atStart.effectGpuTiming;
        taken.liveReshadeUniforms = atStart.liveReshadeUniforms;
        expect(running.getSettings() == taken, "a running game takes over the keys, the look, the HUD and the log level, and keeps what is read when it starts");
        expect(!running.takeOutsideChange(), "a change from outside is taken over once");

        running.setToggleKey("F6");
        want.toggleKey = "F6";
        saveLaterThanBefore(running);
        expect(ConfigSerializer::loadSettings() == want, "a save keeps every setting it did not change, also those the running game does not follow");
    }
    {
        SettingsManager running = startedGame();
        running.setPalette("cyan");
        expect(running.save() && !running.takeOutsideChange(), "a game's own save is no change from outside");
        SettingsManager other = startedGame();
        running.setAccent("ff8800");
        other.setAccent("0088ff");
        other.setPalette("magenta");
        saveLaterThanBefore(other);
        expect(running.takeOutsideChange() && running.getAccent() == "ff8800" && running.getPalette() == "magenta",
               "a choice this game has not saved yet outlives a change from outside");
        saveLaterThanBefore(running);
        expect(ConfigSerializer::loadSettings().accent == "ff8800", "and is saved over it");
    }
    {
        SettingsManager running = startedGame();
        fs::remove(settingsFile());
        expect(running.takeOutsideChange() && running.getPalette() == VkBasaltSettings{}.palette, "without settings.conf a running game goes back to the defaults");
    }
    return failures == 0 ? 0 : 1;
}
