#ifndef DESKTOP_COLOURS_HPP_INCLUDED
#define DESKTOP_COLOURS_HPP_INCLUDED

#include <istream>
#include <optional>

#include "imgui.h"

namespace vkBasalt
{
    struct DesktopColours
    {
        ImVec4 window;
        ImVec4 view;
        ImVec4 button;
        ImVec4 text;
        ImVec4 muted;
        ImVec4 accent;
        ImVec4 warn;
        ImVec4 ok;
        ImVec4 bad;
        ImVec4 info;
    };

    std::optional<DesktopColours> desktopColoursFrom(std::istream& kdeglobals);
    std::optional<DesktopColours> desktopColours();
}

#endif
