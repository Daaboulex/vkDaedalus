#ifndef PROCESSES_HPP_INCLUDED
#define PROCESSES_HPP_INCLUDED

#include <string>
#include <string_view>
#include <vector>

namespace vkBasalt
{
    std::vector<std::string> processArguments(const std::string& processFolder, const std::string& pid);
    bool                     aProcessHasArgument(const std::string& processFolder, const std::vector<std::string_view>& anyOf);
    bool                     electronAppRuns(const std::string& settingsFolder, const std::string& processFolder);
}

#endif
