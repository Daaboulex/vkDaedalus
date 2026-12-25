#pragma once

#include <functional>
#include <string>
#include <vector>

namespace vkBasalt
{
    struct FolderListing
    {
        std::string              folder;
        std::string              above;
        std::vector<std::string> folders;
        std::vector<std::string> files;
        std::string              problem;
    };

    FolderListing listFolder(const std::string& folder, const std::string& fileEnding, const std::function<bool()>& stopped);

    std::string homeShortened(const std::string& path);
}
