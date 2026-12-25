#ifndef STARTED_COMMAND_HPP_INCLUDED
#define STARTED_COMMAND_HPP_INCLUDED

#include <string>
#include <vector>

namespace vkBasalt
{
    std::string executableNamedBy(const std::string& word, const std::string& searchPath);
    std::string filesNamedBy(const std::vector<std::string>& command, const std::string& programWord, const std::string& searchPath);
}

#endif
