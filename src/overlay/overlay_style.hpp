#ifndef OVERLAY_STYLE_HPP_INCLUDED
#define OVERLAY_STYLE_HPP_INCLUDED

#include <optional>
#include <string>

#include "imgui.h"

#include "overlay/palette.hpp"

namespace vkBasalt
{
    const OverlayPalette& activePalette();

    class OverlayColours
    {
    public:
        bool follow(const std::string& wantedScheme, const std::string& wantedAccent);

    private:
        std::string                   scheme;
        std::string                   accent;
        std::optional<DesktopColours> desktop;
    };

    struct FontSize
    {
        static constexpr float caption = 12.0f;
        static constexpr float small   = 13.0f;
        static constexpr float label   = 14.0f;
        static constexpr float body    = 15.0f;
        static constexpr float tile    = 18.0f;
        static constexpr float heading = 20.0f;
        static constexpr float brand   = 21.0f;
    };

    struct OverlayFonts
    {
        ImFont* body    = nullptr;
        ImFont* bold    = nullptr;
        ImFont* heading = nullptr;
    };

    OverlayFonts loadOverlayFonts(ImFontAtlas& atlas);
    void         applyOverlayStyle(ImGuiStyle& style, const OverlayPalette& palette);
    void         scaleOverlayStyle(ImGuiStyle& style, const ImGuiStyle& base, float scale);
    float        separatorAndButtonRowHeight();
}

#endif
