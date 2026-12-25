#ifndef APP_TEST_MADE_UP_LIBRARY_HPP_INCLUDED
#define APP_TEST_MADE_UP_LIBRARY_HPP_INCLUDED

#include "../games_model.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

inline void write(const std::filesystem::path& path, const std::string& text)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

inline std::string read(const std::filesystem::path& path)
{
    std::ostringstream text;
    text << std::ifstream(path, std::ios::binary).rdbuf();
    return text.str();
}

struct MadeUpLibrary
{
    explicit MadeUpLibrary(const std::filesystem::path& work)
        : work(work), home(work / "home"), config(home / ".config/vkdaedalus"), localConfig(home / ".local/share/Steam/userdata/7/config/localconfig.vdf")
    {
        namespace fs = std::filesystem;
        fs::remove_all(work);
        const fs::path state = home / ".local/state";
        const fs::path steam = home / ".local/share/Steam";
        setenv("HOME", home.c_str(), 1);
        setenv("XDG_CONFIG_HOME", (home / ".config").c_str(), 1);
        setenv("XDG_CACHE_HOME", (home / ".cache").c_str(), 1);
        setenv("XDG_DATA_HOME", (home / ".local/share").c_str(), 1);
        setenv("XDG_STATE_HOME", state.c_str(), 1);
        setenv("VKDAEDALUS_LOG_LEVEL", "none", 1);

        write(config / "profiles/default.conf", "effects = cas\n");
        write(config / "profiles/cinematic.conf",
              "gpus = 10de:21c4\n\n# Bloom\nBloom = /home/someone/Shaders/Bloom.fx\nBloom.fBloomThreshold = 0.800000\n\n# Grain.2\n"
              "Grain.2 = /home/someone/Shaders/FilmGrain.fx\n\neffects = cas:Bloom:Grain.2\n");
        write(config / "reshade/Shaders/Bloom.fx", "technique Bloom { }\n");
        write(config / "configs/aurora.x86_64.conf", "");
        write(config / "configs/vkcube.conf", "");
        write(config / "configs/.active_profiles", "aurora.x86_64=cinematic\n");
        write(state / "vkdaedalus/runs/aurora.x86_64.conf", "window = xwayland\ngame = steam:1001\n");
        write(state / "vkdaedalus/runs/vkcube.conf", "window = x11\n");

        write(steam / "steamapps/libraryfolders.vdf", "\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"" + steam.string() + "\"\n\t}\n}\n");
        write(steam / "steamapps/appmanifest_1001.acf",
              "\"AppState\"\n{\n\t\"appid\"\t\t\"1001\"\n\t\"name\"\t\t\"Aurora Drift\"\n\t\"installdir\"\t\t\"Aurora Drift\"\n}\n");
        write(steam / "steamapps/appmanifest_1003.acf",
              "\"AppState\"\n{\n\t\"appid\"\t\t\"1003\"\n\t\"name\"\t\t\"Nightline\"\n\t\"installdir\"\t\t\"Nightline\"\n}\n");
        write(steam / "config/loginusers.vdf", "\"users\"\n{\n\t\"76561197960265735\"\n\t{\n\t\t\"MostRecent\"\t\t\"1\"\n\t}\n}\n");
        write(localConfig, "\"UserLocalConfigStore\"\n{\n\t\"Software\"\n\t{\n\t\t\"Valve\"\n\t\t{\n\t\t\t\"Steam\"\n\t\t\t{\n\t\t\t\t\"apps\"\n\t\t\t\t{\n"
                           "\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n}\n");
        fs::create_directories(home / ".steam");
        fs::create_directory_symlink(steam, home / ".steam/steam");
        write(home / "bin/vkdaedalus-run", "#!/bin/sh\n");
        fs::permissions(home / "bin/vkdaedalus-run", fs::perms::owner_all);
    }

    vkBasalt::GamesEnvironment environment() const
    {
        vkBasalt::GamesEnvironment made;
        made.home          = home.string();
        made.dataHome      = (home / ".local/share").string();
        made.configHome    = (home / ".config").string();
        made.searchPath    = (home / "bin").string();
        made.processFolder = (work / "proc").string();
        return made;
    }

    std::filesystem::path work;
    std::filesystem::path home;
    std::filesystem::path config;
    std::filesystem::path localConfig;
};

#endif
