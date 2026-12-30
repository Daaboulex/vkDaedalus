#include "../src/profile_share.hpp"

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

static const std::string profile =
    "gpus = 10de:21c4,1002:13c0\n"
    "effectsAfterFrameGeneration = false\n"
    "frameGenerationLayer = mako\n"
    "\n"
    "reshadeIncludePath = /home/someone/shaders:/opt/shaders\n"
    "lutFile = /home/someone/luts/warm film.png\n"
    "\n"
    "# global definitions\n"
    "@BUFFER_COLOR_SPACE = 1\n"
    "\n"
    "# Bloom\n"
    "Bloom = /home/someone/.local/share/reshade/Shaders/Bloom.fx\n"
    "Bloom.fBloomThreshold = 0.800000\n"
    "Bloom@USE_LENSDIRT = 0\n"
    "\n"
    "# Grain.2\n"
    "Grain.2 = \"/home/someone/my shaders/FilmGrain.fx\"\n"
    "Grain.2.Intensity = 0.500000\n"
    "\n"
    "# Sharpen.2\n"
    "Sharpen.2 = cas\n"
    "Sharpen.2.casSharpness = 0.700000\n"
    "\n"
    "effects = cas:Bloom:Grain.2:Sharpen.2\n"
    "disabledEffects = Grain.2\n";

int main()
{
    const SharedProfile shared = profileForSharing(profile);
    expect(shared.text.find("gpus") == std::string::npos, "the GPUs of the machine stay behind");
    expect(shared.text.find("reshadeIncludePath") == std::string::npos, "the shader folders of the machine stay behind");
    expect(shared.text.find("/home") == std::string::npos && shared.text.find("someone") == std::string::npos, "no folder of the machine is in the text");
    expect(shared.text.find("Bloom = Bloom.fx\n") != std::string::npos, "an effect names its file alone");
    expect(shared.text.find("Grain.2 = FilmGrain.fx\n") != std::string::npos, "an effect whose name is not its file's still names its file");
    expect(shared.text.find("lutFile = \"warm film.png\"\n") != std::string::npos, "a file name with a blank stays quoted");
    expect(shared.text.find("Bloom.fBloomThreshold = 0.800000\n") != std::string::npos && shared.text.find("Bloom@USE_LENSDIRT = 0\n") != std::string::npos
               && shared.text.find("@BUFFER_COLOR_SPACE = 1\n") != std::string::npos && shared.text.find("# Bloom\n") != std::string::npos
               && shared.text.find("effects = cas:Bloom:Grain.2:Sharpen.2\n") != std::string::npos && shared.text.find("frameGenerationLayer = mako\n") != std::string::npos,
           "every value, definition, comment and list is kept as written");
    expect(shared.files == std::vector<std::string>({"warm film.png", "Bloom.fx", "FilmGrain.fx"}), "the files the profile needs are named once each, in order");
    expect(profileForSharing(shared.text).text == shared.text, "sharing what was shared changes nothing");

    const auto here = [](const std::string& file) { return file == "Bloom.fx" ? std::string("/usr/share/shaders/Bloom.fx") : std::string(); };
    const ReceivedProfile received = profileFromSharing(shared.text, here);
    expect(received.text.find("Bloom = /usr/share/shaders/Bloom.fx\n") != std::string::npos, "an effect whose file is here names it where it lies here");
    expect(received.text.find("Grain.2 = FilmGrain.fx\n") != std::string::npos && received.text.find("lutFile = \"warm film.png\"\n") != std::string::npos,
           "a file that is not here keeps its name");
    expect(received.missing == std::vector<std::string>({"warm film.png", "FilmGrain.fx"}), "the files that are not here are named");
    expect(received.text.find("Sharpen.2 = cas\n") != std::string::npos, "an effect that names a built-in effect, not a file, keeps naming it");
    expect(received.text.find("Bloom.fBloomThreshold = 0.800000\n") != std::string::npos && received.text.find("effects = cas:Bloom:Grain.2:Sharpen.2\n") != std::string::npos,
           "the values come through");

    const ReceivedProfile raw = profileFromSharing(profile, here);
    expect(raw.text == received.text && raw.missing == received.missing, "a profile file copied as it lay is received like a shared one");

    const ReceivedProfile blanks = profileFromSharing("effects = cas\ncasSharpness = 0.4\n", [](const std::string&) { return std::string("/nowhere"); });
    expect(blanks.text == "effects = cas\ncasSharpness = 0.4\n" && blanks.missing.empty(), "a profile naming no file is taken as it is");
    expect(profileForSharing("").text.empty() && profileForSharing("").files.empty(), "an empty profile shares as empty");

    const std::string named = "\"DINN - BASE\" = \"/home/someone/packs/DINN - BASE.fx\"\n"
                              "\"Film #2\" = \"/home/someone/packs/Film #2.fx\"\n"
                              "effects = \"DINN - BASE:Film #2:cas\"\n";
    const SharedProfile   namedShared   = profileForSharing(named);
    const ReceivedProfile namedReceived = profileFromSharing(namedShared.text, [](const std::string& file) { return "/usr/share/shaders/" + file; });
    expect(namedShared.files == std::vector<std::string>({"DINN - BASE.fx", "Film #2.fx"}), "the files of effects with a space or a # in their names are named");
    expect(namedReceived.text.find("\"DINN - BASE\" = \"/usr/share/shaders/DINN - BASE.fx\"\n") != std::string::npos
               && namedReceived.text.find("\"Film #2\" = \"/usr/share/shaders/Film #2.fx\"\n") != std::string::npos,
           "an effect with a space or a # in its name finds its file on the machine that receives it");

    if (failures == 0)
        std::printf("profile share: all cases passed\n");
    return failures == 0 ? 0 : 1;
}
