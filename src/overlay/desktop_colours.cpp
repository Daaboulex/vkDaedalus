#include "overlay/desktop_colours.hpp"

#include <array>
#include <charconv>
#include <cstdlib>
#include <fstream>
#include <string>
#include <string_view>

#include "overlay/overlay_style.hpp"
#include "overlay/palette_names.hpp"

namespace vkBasalt
{
    namespace
    {
        struct Source
        {
            std::string_view group;
            std::string_view key;
            ImVec4 DesktopColours::*colour;
        };

        constexpr std::array<Source, 10> sources = {{
            {"[Colors:Window]", "BackgroundNormal", &DesktopColours::window},
            {"[Colors:View]", "BackgroundNormal", &DesktopColours::view},
            {"[Colors:Button]", "BackgroundNormal", &DesktopColours::button},
            {"[Colors:Window]", "ForegroundNormal", &DesktopColours::text},
            {"[Colors:Window]", "ForegroundInactive", &DesktopColours::muted},
            {"[Colors:View]", "DecorationFocus", &DesktopColours::accent},
            {"[Colors:Window]", "ForegroundNeutral", &DesktopColours::warn},
            {"[Colors:Window]", "ForegroundPositive", &DesktopColours::ok},
            {"[Colors:Window]", "ForegroundNegative", &DesktopColours::bad},
            {"[Colors:Window]", "ForegroundActive", &DesktopColours::info},
        }};

        std::optional<ImVec4> colourFrom(std::string_view value)
        {
            if (value.starts_with('#'))
            {
                const std::optional<uint32_t> rgb = accentFrom(value.substr(1));
                return rgb ? std::optional(hexColour(*rgb)) : std::nullopt;
            }
            std::array<float, 3> channels{};
            for (size_t i = 0; i < channels.size(); i++)
            {
                int        level = 0;
                const auto [end, problem] = std::from_chars(value.data(), value.data() + value.size(), level);
                if (problem != std::errc() || level < 0 || level > 255)
                    return std::nullopt;
                channels[i] = static_cast<float>(level) / 255.0f;
                value.remove_prefix(static_cast<size_t>(end - value.data()));
                if (i + 1 < channels.size())
                {
                    if (!value.starts_with(','))
                        return std::nullopt;
                    value.remove_prefix(1);
                }
            }
            if (!value.empty() && !value.starts_with(','))
                return std::nullopt;
            return ImVec4(channels[0], channels[1], channels[2], 1.0f);
        }
    }

    std::optional<DesktopColours> desktopColoursFrom(std::istream& kdeglobals)
    {
        DesktopColours                    read;
        std::array<bool, sources.size()> found{};
        std::string                       group;
        for (std::string line; std::getline(kdeglobals, line);)
        {
            if (line.starts_with('['))
            {
                group = line;
                continue;
            }
            const size_t equals = line.find('=');
            if (equals == std::string::npos)
                continue;
            const std::string_view key = std::string_view(line).substr(0, equals);
            for (size_t i = 0; i < sources.size(); i++)
                if (sources[i].group == group && sources[i].key == key)
                {
                    const std::optional<ImVec4> colour = colourFrom(std::string_view(line).substr(equals + 1));
                    if (!colour)
                        return std::nullopt;
                    read.*sources[i].colour = *colour;
                    found[i]                = true;
                }
        }
        for (const bool one : found)
            if (!one)
                return std::nullopt;
        return read;
    }

    std::optional<DesktopColours> desktopColours()
    {
        const char*       chosen = std::getenv("XDG_CONFIG_HOME");
        const char*       home   = std::getenv("HOME");
        const std::string folder = chosen && *chosen ? std::string(chosen) : home ? std::string(home) + "/.config" : std::string();
        if (folder.empty())
            return std::nullopt;
        std::ifstream file(folder + "/kdeglobals");
        return file ? desktopColoursFrom(file) : std::nullopt;
    }
}
