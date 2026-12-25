#ifndef JSON_FILE_HPP_INCLUDED
#define JSON_FILE_HPP_INCLUDED

#include "../file_text.hpp"

#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>

namespace vkBasalt
{
    using Json = nlohmann::ordered_json;

    struct JsonFile
    {
        std::optional<std::string> text;
        Json                       value;
        std::string                problem;
    };

    inline JsonFile readJson(const std::string& path)
    {
        JsonFile       read;
        const FileText file = readFileText(path);
        read.problem        = file.problem;
        if (!file.exists || !file.problem.empty())
            return read;
        read.text  = file.text;
        read.value = Json::parse(file.text, nullptr, false);
        if (read.value.is_discarded())
        {
            read.value   = nullptr;
            read.problem = path + " is not valid JSON";
        }
        return read;
    }

    inline const Json& jsonAt(const Json& object, std::string_view key)
    {
        static const Json nothing;
        if (!object.is_object())
            return nothing;
        const auto found = object.find(key);
        return found == object.end() ? nothing : *found;
    }

    inline std::string jsonText(const Json& object, std::string_view key)
    {
        const Json& value = jsonAt(object, key);
        return value.is_string() ? value.get<std::string>() : std::string();
    }

    inline bool jsonTrue(const Json& object, std::string_view key)
    {
        const Json& value = jsonAt(object, key);
        return value.is_boolean() && value.get<bool>();
    }
}

#endif
