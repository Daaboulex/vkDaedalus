#include "overlay/folder_listing.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <system_error>
#include <tuple>

namespace vkBasalt
{
    namespace
    {
        using ReadingOrder = std::set<std::tuple<bool, std::string, std::string>>;

        std::string lowered(std::string text)
        {
            std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return text;
        }

        void add(ReadingOrder& names, const std::string& name)
        {
            const bool hidden = name.front() == '.';
            names.emplace(hidden, lowered(name), name);
        }

        std::vector<std::string> inOrder(const ReadingOrder& names)
        {
            std::vector<std::string> ordered;
            for (const auto& [hidden, key, name] : names)
                ordered.push_back(name);
            return ordered;
        }

        std::filesystem::path withoutEndingSlash(const std::string& folder)
        {
            const std::filesystem::path clean = std::filesystem::path(folder).lexically_normal();
            return clean.has_filename() ? clean : clean.parent_path();
        }
    }

    FolderListing listFolder(const std::string& folder, const std::string& fileEnding, const std::function<bool()>& stopped)
    {
        const std::filesystem::path here  = withoutEndingSlash(folder);
        const std::filesystem::path above = here.parent_path();
        FolderListing               listing;
        listing.folder = here.string();
        listing.above  = above == here ? "" : above.string();

        ReadingOrder    folders;
        ReadingOrder    files;
        std::error_code problem;
        for (std::filesystem::directory_iterator entry(here, problem), end; !problem && entry != end && !stopped(); entry.increment(problem))
        {
            std::error_code   gone;
            const std::string name = entry->path().filename().string();
            if (entry->is_directory(gone))
                add(folders, name);
            else if (!fileEnding.empty() && lowered(name).ends_with(fileEnding) && entry->is_regular_file(gone))
                add(files, name);
        }
        if (problem)
            listing.problem = listing.folder + " cannot be read: " + problem.message();
        listing.folders = inOrder(folders);
        listing.files   = inOrder(files);
        return listing;
    }

    std::string homeShortened(const std::string& path)
    {
        const char* set = std::getenv("HOME");
        if (set == nullptr || *set == '\0')
            return path;
        const std::string home = withoutEndingSlash(set).string();
        return path.starts_with(home + "/") ? "~" + path.substr(home.size()) : path;
    }
}
