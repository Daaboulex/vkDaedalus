#include "processes.hpp"

#include "../file_text.hpp"

#include <algorithm>
#include <filesystem>

namespace vkBasalt
{
    namespace
    {
        namespace fs = std::filesystem;

        bool isProcessId(std::string_view text)
        {
            return !text.empty() && std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
        }
    }

    std::vector<std::string> processArguments(const std::string& processFolder, const std::string& pid)
    {
        std::vector<std::string> arguments;
        const std::string        line = readFileText(processFolder + "/" + pid + "/cmdline").text;
        for (size_t from = 0; from < line.size();)
        {
            const size_t end = std::min(line.find('\0', from), line.size());
            arguments.push_back(line.substr(from, end - from));
            from = end + 1;
        }
        return arguments;
    }

    bool aProcessHasArgument(const std::string& processFolder, const std::vector<std::string_view>& anyOf)
    {
        std::error_code unreadable;
        for (const fs::directory_entry& entry : fs::directory_iterator(processFolder, unreadable))
        {
            const std::string pid = entry.path().filename().string();
            if (!isProcessId(pid))
                continue;
            const std::vector<std::string> arguments = processArguments(processFolder, pid);
            if (std::any_of(arguments.begin(), arguments.end(),
                            [&](const std::string& argument) { return std::find(anyOf.begin(), anyOf.end(), argument) != anyOf.end(); }))
                return true;
        }
        return false;
    }

    bool electronAppRuns(const std::string& settingsFolder, const std::string& processFolder)
    {
        std::error_code   none;
        const std::string holder = fs::read_symlink(settingsFolder + "/SingletonLock", none).string();
        const size_t      dash   = holder.rfind('-');
        if (none || dash == std::string::npos || !isProcessId(std::string_view(holder).substr(dash + 1)))
            return false;
        const std::string              app       = fs::path(settingsFolder).filename().string();
        const std::vector<std::string> arguments = processArguments(processFolder, holder.substr(dash + 1));
        return std::any_of(arguments.begin(), arguments.end(), [&](const std::string& argument) { return argument.find(app) != std::string::npos; });
    }
}
