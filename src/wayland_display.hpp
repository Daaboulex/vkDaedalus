#pragma once

struct wl_display;

namespace vkBasalt
{
    void setWaylandDisplay(wl_display* display);

    wl_display* getWaylandDisplay();

    void noteX11Instance();

    void noteX11Surface();

    bool isWayland();
}
