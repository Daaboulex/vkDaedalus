#ifndef FILE_TEXT_HPP_INCLUDED
#define FILE_TEXT_HPP_INCLUDED

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace vkBasalt
{
    struct WriteRules
    {
        bool                                  followLinks    = false;
        bool                                  refuseReadOnly = false;
        std::optional<std::filesystem::perms> newFilePermissions;
        std::string_view                      writer = "the overlay";
    };

    struct FileText
    {
        bool        exists = false;
        std::string text;
        std::string problem;
    };

    bool     refused(std::string& problem, std::string why);
    FileText readFileText(const std::string& path);
    bool     replaceFileAtomically(
            const std::string& path, const std::string& text, std::string_view whoseFile, const WriteRules& rules, std::string& problem);
}

#endif
