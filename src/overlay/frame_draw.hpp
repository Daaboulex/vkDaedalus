#ifndef FRAME_DRAW_HPP_INCLUDED
#define FRAME_DRAW_HPP_INCLUDED

#include "imgui.h"

#include "overlay/frame_layout.hpp"
#include "overlay/icon.hpp"
#include "overlay/overlay_style.hpp"

namespace vkBasalt
{
    struct TileState
    {
        bool clicked = false;
        bool hovered = false;
        bool held    = false;
    };

    ImVec2 topLeft(const LayoutRect& rect);
    ImVec2 bottomRight(const LayoutRect& rect);

    void drawIcon(ImDrawList* list, Icon icon, ImVec2 at, float size, ImU32 colour);
    void drawWing(ImDrawList* list, ImVec2 at, float side, const OverlayPalette& palette, bool warns = false);
    void drawKeyCap(ImDrawList* list, ImFont* font, float fontSize, ImVec2 at, const char* key, const OverlayPalette& palette);
    ImVec2 keyCapSize(ImFont* font, float fontSize, const char* key);

    TileState hitArea(const char* label, const LayoutRect& rect, bool enabled);
}

#endif
