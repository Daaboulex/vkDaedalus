#pragma once

#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>

struct wl_display;
struct wl_registry;
struct wl_surface;

namespace vkBasalt
{
    enum class RefreshRate
    {
        Fixed,
        Variable,
    };

    inline std::string refreshWords(std::optional<double> displayHz, std::optional<RefreshRate> rate)
    {
        const bool variable = rate == RefreshRate::Variable;
        if (!displayHz)
            return variable ? "Variable" : "";
        char words[48];
        std::snprintf(words, sizeof(words), variable ? "Variable, up to %.2f Hz" : rate ? "%.2f Hz, fixed" : "%.2f Hz", *displayHz);
        return words;
    }

    struct WaylandWindow
    {
        wl_display* connection = nullptr;
        wl_surface* surface    = nullptr;
    };

    void bindPresentation(wl_display* connection, wl_registry* registry, uint32_t name);

    void askRefreshRate(const WaylandWindow& window);

    std::optional<RefreshRate> refreshRateReported();

    void releasePresentation();
}
