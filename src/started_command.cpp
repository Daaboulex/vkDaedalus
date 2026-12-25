#include "started_command.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string_view>

#include <unistd.h>

namespace vkBasalt
{
    namespace
    {
        namespace fs = std::filesystem;

        bool isFile(const fs::path& path)
        {
            std::error_code unreadable;
            return fs::is_regular_file(path, unreadable);
        }

        bool canBeStarted(const fs::path& path)
        {
            return isFile(path) && access(path.c_str(), X_OK) == 0;
        }

        bool isWindowsProgram(const std::string& word)
        {
            constexpr std::string_view suffix = ".exe";
            return word.size() > suffix.size()
                   && std::equal(suffix.rbegin(), suffix.rend(), word.rbegin(), [](char a, char b) { return a == std::tolower(static_cast<unsigned char>(b)); });
        }

        std::string fileAt(const std::string& word)
        {
            if (word.empty() || !isFile(word))
                return "";
            std::error_code   nowhere;
            const fs::path    whole = fs::absolute(word, nowhere);
            return nowhere ? "" : whole.lexically_normal().string();
        }
    }

    std::string executableNamedBy(const std::string& word, const std::string& searchPath)
    {
        const bool isAPath = word.find('/') != std::string::npos;
        if (isAPath || isWindowsProgram(word))
        {
            const std::string file = fileAt(word);
            return file.empty() ? word : file;
        }
        for (size_t from = 0; !word.empty() && from <= searchPath.size();)
        {
            const size_t      end    = std::min(searchPath.find(':', from), searchPath.size());
            const std::string folder = searchPath.substr(from, end - from);
            if (!folder.empty() && canBeStarted(fs::path(folder) / word))
                return (fs::path(folder) / word).string();
            from = end + 1;
        }
        return word;
    }

    std::string filesNamedBy(const std::vector<std::string>& command, const std::string& programWord, const std::string& searchPath)
    {
        if (isWindowsProgram(programWord))
            return executableNamedBy(programWord, searchPath);
        const auto separator = std::find(command.rbegin(), command.rend(), std::string("--"));
        const auto first     = separator == command.rend() ? command.begin() : separator.base();
        std::string files;
        for (auto word = first; word != command.end(); ++word)
        {
            const std::string file = word == first ? executableNamedBy(*word, searchPath) : fileAt(*word);
            if (!file.empty())
                files += (files.empty() ? "" : " ") + file;
        }
        return files;
    }
}
