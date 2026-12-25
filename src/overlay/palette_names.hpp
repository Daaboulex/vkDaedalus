#pragma once

#include <array>
#include <charconv>
#include <cstdint>
#include <optional>
#include <string_view>

namespace vkBasalt
{
    struct PaletteName
    {
        std::string_view word;
        std::string_view shown;
    };

    inline constexpr std::string_view followDesktop = "desktop";

    inline constexpr std::array<PaletteName, 11> paletteNames = {{
        {"breeze", "Breeze purple"},
        {followDesktop, "KDE desktop"},
        {"soft", "Daaboulex, soft"},
        {"vivid", "Daaboulex, vivid"},
        {"violet", "Violet on plain panels"},
        {"blue", "Blue, the original"},
        {"deepblue", "Deep blue"},
        {"steel", "Steel"},
        {"cyan", "Cyan"},
        {"magenta", "Magenta"},
        {"lightblue", "Blue on lighter panels"},
    }};

    inline std::optional<uint32_t> accentFrom(std::string_view word)
    {
        uint32_t rgb = 0;
        if (word.size() != 6)
            return std::nullopt;
        const auto [end, problem] = std::from_chars(word.data(), word.data() + word.size(), rgb, 16);
        return problem == std::errc() && end == word.data() + word.size() ? std::optional(rgb) : std::nullopt;
    }

    inline bool isPaletteWord(std::string_view word)
    {
        for (const PaletteName& name : paletteNames)
            if (name.word == word)
                return true;
        return false;
    }
}
