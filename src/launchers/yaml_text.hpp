#ifndef YAML_TEXT_HPP_INCLUDED
#define YAML_TEXT_HPP_INCLUDED

#include <optional>
#include <string>
#include <string_view>

namespace vkBasalt
{
    struct YamlText
    {
        std::optional<std::string> value;
        std::string                problem;
    };

    YamlText yamlTextIn(const std::string& file, std::string_view section, std::string_view key);

    std::optional<std::string> withYamlText(
        const std::string& file, std::string_view section, std::string_view key, const std::optional<std::string>& value, std::string& problem);
}

#endif
