#include "wayland_refresh.hpp"

#include "presentation-time-client-protocol.h"
#include "presentation-time-server-protocol.h"

#include <wayland-client.h>
#include <wayland-server.h>

#include <cstdio>
#include <cstring>
#include <optional>
#include <vector>

#include <sys/socket.h>

using namespace vkBasalt;

namespace
{
    int failures = 0;

    void expect(bool holds, const char* what)
    {
        if (holds)
            return;
        std::printf("FAIL: %s\n", what);
        failures++;
    }

    struct Compositor
    {
        wl_display*               display = wl_display_create();
        std::vector<wl_resource*> waiting;
        int                       boundVersion = 0;
        int                       asked        = 0;
    } compositor;

    void feedbackGone(wl_resource* feedback)
    {
        std::erase(compositor.waiting, feedback);
    }

    void feedbackAsked(wl_client* client, wl_resource* presentation, wl_resource*, uint32_t id)
    {
        wl_resource* const feedback = wl_resource_create(client, &wp_presentation_feedback_interface, wl_resource_get_version(presentation), id);
        wl_resource_set_implementation(feedback, nullptr, nullptr, feedbackGone);
        compositor.waiting.push_back(feedback);
        compositor.asked++;
    }

    void destroyResource(wl_client*, wl_resource* resource)
    {
        wl_resource_destroy(resource);
    }

    void bindPresentationGlobal(wl_client* client, void*, uint32_t version, uint32_t id)
    {
        static const struct wp_presentation_interface requests = {.destroy = destroyResource, .feedback = feedbackAsked};
        compositor.boundVersion                                = static_cast<int>(version);
        wl_resource_set_implementation(wl_resource_create(client, &wp_presentation_interface, static_cast<int>(version), id), &requests, nullptr, nullptr);
    }

    void createSurface(wl_client* client, wl_resource* resource, uint32_t id)
    {
        static const struct wl_surface_interface requests = [] {
            struct wl_surface_interface known = {};
            known.destroy                     = destroyResource;
            return known;
        }();
        wl_resource_set_implementation(wl_resource_create(client, &wl_surface_interface, wl_resource_get_version(resource), id), &requests, nullptr, nullptr);
    }

    void bindCompositorGlobal(wl_client* client, void*, uint32_t version, uint32_t id)
    {
        static const struct wl_compositor_interface requests = [] {
            struct wl_compositor_interface known = {};
            known.create_surface                 = createSurface;
            return known;
        }();
        wl_resource_set_implementation(wl_resource_create(client, &wl_compositor_interface, static_cast<int>(version), id), &requests, nullptr, nullptr);
    }

    wl_display* game = nullptr;

    void globalSeen(void* data, wl_registry* registry, uint32_t name, const char* interface, uint32_t)
    {
        if (std::strcmp(interface, wl_compositor_interface.name) == 0)
            *static_cast<wl_compositor**>(data) = static_cast<wl_compositor*>(wl_registry_bind(registry, name, &wl_compositor_interface, 1));
        else if (std::strcmp(interface, wp_presentation_interface.name) == 0)
            bindPresentation(game, registry, name);
    }

    void globalGone(void*, wl_registry*, uint32_t) {}

    void exchange()
    {
        wl_display_flush(game);
        wl_event_loop_dispatch(wl_display_get_event_loop(compositor.display), 0);
        wl_display_flush_clients(compositor.display);
        while (wl_display_prepare_read(game) != 0)
            wl_display_dispatch_pending(game);
        wl_display_read_events(game);
        wl_display_dispatch_pending(game);
    }

    void present(uint32_t refreshNanoseconds)
    {
        for (wl_resource* const feedback : std::vector<wl_resource*>(compositor.waiting))
        {
            wp_presentation_feedback_send_presented(feedback, 0, 0, 0, refreshNanoseconds, 0, 0, WP_PRESENTATION_FEEDBACK_KIND_VSYNC);
            wl_resource_destroy(feedback);
        }
        exchange();
    }

    void discard()
    {
        for (wl_resource* const feedback : std::vector<wl_resource*>(compositor.waiting))
        {
            wp_presentation_feedback_send_discarded(feedback);
            wl_resource_destroy(feedback);
        }
        exchange();
    }
}

int main()
{
    expect(refreshWords(165.0, std::nullopt) == "165.00 Hz", "a compositor that says nothing of the rate leaves the display's mode alone");
    expect(refreshWords(165.0, RefreshRate::Fixed) == "165.00 Hz, fixed", "a constant rate is called fixed");
    expect(refreshWords(165.0, RefreshRate::Variable) == "Variable, up to 165.00 Hz", "a variable rate names the mode as its top");
    expect(refreshWords(std::nullopt, RefreshRate::Variable) == "Variable", "a variable rate is named where the display's mode is not known");
    expect(refreshWords(std::nullopt, std::nullopt).empty(), "with nothing known there is nothing to show");

    int ends[2] = {-1, -1};
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, ends) != 0)
        return 1;
    wl_global_create(compositor.display, &wl_compositor_interface, 1, nullptr, bindCompositorGlobal);
    wl_global_create(compositor.display, &wp_presentation_interface, wp_presentation_interface.version, nullptr, bindPresentationGlobal);
    wl_client_create(compositor.display, ends[0]);
    game = wl_display_connect_to_fd(ends[1]);
    if (game == nullptr)
        return 1;

    static constexpr wl_registry_listener registryListener = {.global = globalSeen, .global_remove = globalGone};
    wl_compositor*                        shell            = nullptr;
    wl_registry* const                    registry         = wl_display_get_registry(game);
    wl_registry_add_listener(registry, &registryListener, &shell);
    exchange();
    if (shell == nullptr)
        return 1;
    wl_surface* const window = wl_compositor_create_surface(shell);
    exchange();

    expect(compositor.boundVersion == 1, "the presentation protocol is bound at version 1, the one that has to send 0 for a variable rate");
    expect(!refreshRateReported(), "nothing is known before the compositor answers");
    askRefreshRate({});
    askRefreshRate({game, nullptr});
    askRefreshRate({nullptr, window});
    exchange();
    expect(compositor.asked == 0, "a window that is not on the connection the protocol was bound on asks nothing");

    askRefreshRate({game, window});
    askRefreshRate({game, window});
    exchange();
    expect(compositor.asked == 1, "one question is open at a time");
    present(6060606);
    expect(refreshRateReported() == RefreshRate::Fixed, "a refresh interval means a constant rate");

    askRefreshRate({game, window});
    exchange();
    discard();
    expect(refreshRateReported() == RefreshRate::Fixed, "a frame never shown says nothing of the rate");

    askRefreshRate({game, window});
    exchange();
    expect(compositor.asked == 3, "a frame never shown is asked about again");
    present(0);
    expect(refreshRateReported() == RefreshRate::Variable, "an interval of 0 means no constant rate");

    askRefreshRate({game, window});
    exchange();
    releasePresentation();
    present(6060606);
    expect(!refreshRateReported(), "a released connection knows nothing");
    expect(wl_display_get_error(game) == 0, "no request breaks the protocol");

    wl_surface_destroy(window);
    wl_compositor_destroy(shell);
    wl_registry_destroy(registry);
    exchange();
    wl_display_disconnect(game);
    wl_display_destroy_clients(compositor.display);
    wl_display_destroy(compositor.display);
    if (failures == 0)
        std::printf("the refresh rate is read as the compositor reports it\n");
    return failures == 0 ? 0 : 1;
}
