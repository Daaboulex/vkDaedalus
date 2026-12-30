#include "wayland_refresh.hpp"

#include "logger.hpp"

#include "presentation-time-client-protocol.h"

#include <wayland-client.h>

namespace vkBasalt
{
    static wl_display*                      boundOn      = nullptr;
    static wp_presentation*                 presentation = nullptr;
    static struct wp_presentation_feedback* asked        = nullptr;
    static std::optional<RefreshRate>       reported;

    // why: only version 1 makes the compositor send a refresh of 0 for a display with no constant rate
    static constexpr uint32_t versionThatSendsZeroForVariable = 1;

    static void answered(struct wp_presentation_feedback* feedback)
    {
        wp_presentation_feedback_destroy(feedback);
        asked = nullptr;
    }

    static void feedbackSyncOutput(void*, struct wp_presentation_feedback*, wl_output*) {}

    static void feedbackPresented(void*, struct wp_presentation_feedback* feedback, uint32_t, uint32_t, uint32_t, uint32_t refreshNanoseconds, uint32_t,
                                  uint32_t, uint32_t)
    {
        answered(feedback);
        const RefreshRate now = refreshNanoseconds == 0 ? RefreshRate::Variable : RefreshRate::Fixed;
        if (reported != now)
            Logger::info(now == RefreshRate::Variable ? "the display refreshes at a variable rate, as the compositor reports for the game's last frame"
                                                      : "the display refreshes at a fixed rate, as the compositor reports for the game's last frame");
        reported = now;
    }

    static void feedbackDiscarded(void*, struct wp_presentation_feedback* feedback)
    {
        answered(feedback);
    }

    static constexpr wp_presentation_feedback_listener feedbackListener = {
        .sync_output = feedbackSyncOutput,
        .presented   = feedbackPresented,
        .discarded   = feedbackDiscarded,
    };

    void bindPresentation(wl_display* connection, wl_registry* registry, uint32_t name)
    {
        if (presentation)
            return;
        presentation = static_cast<wp_presentation*>(wl_registry_bind(registry, name, &wp_presentation_interface, versionThatSendsZeroForVariable));
        boundOn      = connection;
    }

    void askRefreshRate(const WaylandWindow& window)
    {
        const bool onOurConnection = window.connection == boundOn;
        if (!presentation || !window.surface || !onOurConnection || asked)
            return;
        asked = wp_presentation_feedback(presentation, window.surface);
        if (asked)
            wp_presentation_feedback_add_listener(asked, &feedbackListener, nullptr);
    }

    std::optional<RefreshRate> refreshRateReported()
    {
        return reported;
    }

    void releasePresentation()
    {
        if (asked)
            answered(asked);
        if (presentation)
        {
            wp_presentation_destroy(presentation);
            presentation = nullptr;
        }
        boundOn = nullptr;
        reported.reset();
    }
}
