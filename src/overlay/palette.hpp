#ifndef PALETTE_HPP_INCLUDED
#define PALETTE_HPP_INCLUDED

#include <cstdint>
#include <optional>
#include <string_view>

#include "imgui.h"

#include "overlay/desktop_colours.hpp"
#include "overlay/status_badge.hpp"

namespace vkBasalt
{
    constexpr ImVec4 hexColour(uint32_t rgb, float alpha = 1.0f)
    {
        return ImVec4(static_cast<float>((rgb >> 16) & 0xFF) / 255.0f, static_cast<float>((rgb >> 8) & 0xFF) / 255.0f,
                      static_cast<float>(rgb & 0xFF) / 255.0f, alpha);
    }

    struct OverlayPalette
    {
        ImVec4 accent;
        ImVec4 strong;
        ImVec4 onStrong;
        ImVec4 panel;
        ImVec4 raised;
        ImVec4 row;
        ImVec4 control;
        ImVec4 bar;
        ImVec4 tint;
        ImVec4 warn;
        ImVec4 ok;
        ImVec4 bad;
        ImVec4 info;
        ImVec4 text      = hexColour(0xE9ECEF);
        ImVec4 bright    = hexColour(0xFFFFFF);
        ImVec4 secondary = hexColour(0xC9D0D7);
        ImVec4 muted     = hexColour(0xA3ACB6);
        ImVec4 faint     = hexColour(0x919AA6);
        ImVec4 disabled  = hexColour(0x6B7480);
        ImVec4 line      = hexColour(0x20262E);
        ImVec4 edge      = hexColour(0x343C46);
        ImVec4 chipEdge  = hexColour(0x3A424C);
        ImVec4 well      = hexColour(0x0C0F13);
        ImVec4 hairline  = hexColour(0xFFFFFF, 0.06f);
    };

    OverlayPalette overlayPalette(std::string_view word, std::string_view accent = {}, const std::optional<DesktopColours>& desktop = std::nullopt);

    namespace ui
    {
        constexpr float badgeTint = 0.16f;

        ImVec4 mix(const ImVec4& a, const ImVec4& b, float t);
        ImVec4 toneInk(Tone tone, const OverlayPalette& palette);
        ImVec4 badgeTextInk(Tone tone, const OverlayPalette& palette);
    }
}

#endif
