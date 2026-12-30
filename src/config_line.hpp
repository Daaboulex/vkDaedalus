#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace vkBasalt
{
    struct ConfigLine
    {
        std::string key;
        std::string value;
    };

    inline std::optional<ConfigLine> configLineOf(std::string_view line)
    {
        ConfigLine read;
        bool       inQuotes    = false;
        bool       foundEquals = false;
        for (const char c : line)
        {
            if (c == '"')
                inQuotes = !inQuotes;
            else if (inQuotes)
                (foundEquals ? read.value : read.key) += c;
            else if (c == '#')
                break;
            else if (c == '=')
                foundEquals = true;
            else if (c != ' ' && c != '\t')
                (foundEquals ? read.value : read.key) += c;
        }
        if (read.key.empty() || !foundEquals)
            return std::nullopt;
        return read;
    }

    inline std::string quoteForConfig(std::string_view text)
    {
        if (text.find_first_of(" \t#=\"") == std::string_view::npos)
            return std::string(text);
        std::string quoted = "\"";
        for (const char c : text)
            if (c != '"')
                quoted += c;
        return quoted + '"';
    }
}
