#include "../src/launchers/launch_options.hpp"

#include <cstdio>
#include <string>

using namespace vkBasalt;

static int failures = 0;

static void expectText(const std::string& got, const std::string& want, const char* what)
{
    if (got != want)
    {
        std::printf("FAIL %s: got [%s], wanted [%s]\n", what, got.c_str(), want.c_str());
        failures++;
    }
}

static void expectBool(bool got, bool want, const char* what)
{
    if (got != want)
    {
        std::printf("FAIL %s: got %s, wanted %s\n", what, got ? "true" : "false", want ? "true" : "false");
        failures++;
    }
}

static void expectRoundTrip(const std::string& options, const std::string& with, const std::string& without, const char* what)
{
    expectText(launchWithVkDaedalus(options), with, what);
    expectBool(launchRunsVkDaedalus(with), true, what);
    expectText(launchWithVkDaedalus(with), with, what);
    expectText(launchWithoutVkDaedalus(with), without, what);
    expectBool(launchRunsVkDaedalus(without), false, what);
}

int main()
{
    expectRoundTrip("", "vkdaedalus-run %command%", "", "a game with no options");
    expectRoundTrip("   ", "vkdaedalus-run %command%", "", "options of blanks alone");
    expectRoundTrip("-novid -console", "vkdaedalus-run %command% -novid -console", "-novid -console", "arguments alone go behind the command");
    expectRoundTrip("%command% -novid", "vkdaedalus-run %command% -novid", "-novid", "a bare command word");
    expectRoundTrip("MANGOHUD=1 gamemoderun %command% -novid",
                    "MANGOHUD=1 gamemoderun vkdaedalus-run %command% -novid",
                    "MANGOHUD=1 gamemoderun %command% -novid",
                    "it runs last before the game, behind every other wrapper");
    expectRoundTrip("gamescope -W 2560 -H 1440 -- %command%",
                    "gamescope -W 2560 -H 1440 -- vkdaedalus-run %command%",
                    "gamescope -W 2560 -H 1440 -- %command%",
                    "inside gamescope");
    expectRoundTrip("DXVK_CONFIG=\"d3d11.maxTessFactor = 8\" %command%",
                    "DXVK_CONFIG=\"d3d11.maxTessFactor = 8\" vkdaedalus-run %command%",
                    "DXVK_CONFIG=\"d3d11.maxTessFactor = 8\" %command%",
                    "a quoted value with blanks stays one word");
    expectRoundTrip("NOTE='%command% is not here' %command%",
                    "NOTE='%command% is not here' vkdaedalus-run %command%",
                    "NOTE='%command% is not here' %command%",
                    "the command word inside quotes with other text is not the command");

    expectBool(launchRunsVkDaedalus("/usr/bin/vkdaedalus-run %command%"), true, "named by its path");
    expectBool(launchRunsVkDaedalus("my-vkdaedalus-run %command%"), false, "another program whose name ends the same");
    expectBool(launchRunsVkDaedalus("vkdaedalus-run"), false, "without the command word Steam passes it to the game as an argument");
    expectBool(launchRunsVkDaedalus("%command% vkdaedalus-run"), false, "behind the command it is an argument of the game");
    expectText(launchWithoutVkDaedalus("/usr/bin/vkdaedalus-run --profile cinematic %command% -novid"), "-novid",
               "its own profile option leaves with it");
    expectText(launchWithoutVkDaedalus("FOO=1 vkdaedalus-run --profile cinematic %command%"), "FOO=1 %command%", "what stood before it stays");
    expectText(launchWithoutVkDaedalus("%command% -novid"), "%command% -novid", "options without it are not touched");
    expectText(launchWithVkDaedalus("%command% vkdaedalus-run"), "vkdaedalus-run %command% vkdaedalus-run",
               "an argument of that name does not count as running it");

    if (failures == 0)
        std::printf("launch options: all cases passed\n");
    return failures == 0 ? 0 : 1;
}
