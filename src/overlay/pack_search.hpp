#pragma once

#include <functional>
#include <string>
#include <vector>

namespace vkBasalt
{
    struct PackFolders
    {
        std::string              folder;
        std::vector<std::string> shaders;
        std::vector<std::string> textures;
        std::string              problem;
    };

    PackFolders lookInPack(const std::string& pack, const std::function<bool()>& stopped);
}
