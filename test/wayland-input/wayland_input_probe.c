#define VK_USE_PLATFORM_WAYLAND_KHR
#include "../clear-presenter/clear_presenter.h"

#include "pointer-constraints-unstable-v1-client-protocol.h"
#include "relative-pointer-unstable-v1-client-protocol.h"
#include "xdg-shell-client-protocol.h"

#include <string.h>
#include <unistd.h>
#include <wayland-client.h>

enum
{
    WINDOW_WIDTH  = 1280,
    WINDOW_HEIGHT = 720
};

struct probe
{
    struct wl_compositor*                   compositor;
    struct xdg_wm_base*                     shell;
    struct wl_seat*                         seat;
    struct zwp_pointer_constraints_v1*      constraints;
    struct zwp_relative_pointer_manager_v1* relativeManager;
    struct wl_pointer*                      pointer;
    struct wl_keyboard*                     keyboard;
    int                                     holding;
    int                                     configured;
};

static int fail(const char* why)
{
    fprintf(stderr, "wayland-input-probe: %s\n", why);
    return 1;
}

static void pointerEnter(void* data, struct wl_pointer* pointer, uint32_t serial, struct wl_surface* surface, wl_fixed_t x, wl_fixed_t y)
{
    fprintf(stderr, "wayland-input-probe: pointer entered\n");
}

static void pointerLeave(void* data, struct wl_pointer* pointer, uint32_t serial, struct wl_surface* surface)
{
}

static void pointerMotion(void* data, struct wl_pointer* pointer, uint32_t time, wl_fixed_t x, wl_fixed_t y)
{
    fprintf(stderr, "wayland-input-probe: motion %d %d\n", wl_fixed_to_int(x), wl_fixed_to_int(y));
}

static void pointerButton(void* data, struct wl_pointer* pointer, uint32_t serial, uint32_t time, uint32_t button, uint32_t state)
{
    if (state == WL_POINTER_BUTTON_STATE_PRESSED)
        fprintf(stderr, "wayland-input-probe: button press %u\n", button);
}

static void pointerAxis(void* data, struct wl_pointer* pointer, uint32_t time, uint32_t axis, wl_fixed_t value)
{
}

static void pointerFrame(void* data, struct wl_pointer* pointer)
{
}

static void pointerAxisSource(void* data, struct wl_pointer* pointer, uint32_t source)
{
}

static void pointerAxisStop(void* data, struct wl_pointer* pointer, uint32_t time, uint32_t axis)
{
}

static void pointerAxisDiscrete(void* data, struct wl_pointer* pointer, uint32_t axis, int32_t discrete)
{
}

static const struct wl_pointer_listener pointerListener = {
    .enter         = pointerEnter,
    .leave         = pointerLeave,
    .motion        = pointerMotion,
    .button        = pointerButton,
    .axis          = pointerAxis,
    .frame         = pointerFrame,
    .axis_source   = pointerAxisSource,
    .axis_stop     = pointerAxisStop,
    .axis_discrete = pointerAxisDiscrete,
};

static void keyboardKeymap(void* data, struct wl_keyboard* keyboard, uint32_t format, int32_t fd, uint32_t size)
{
    close(fd);
}

static void keyboardEnter(void* data, struct wl_keyboard* keyboard, uint32_t serial, struct wl_surface* surface, struct wl_array* keys)
{
    fprintf(stderr, "wayland-input-probe: keyboard entered\n");
}

static void keyboardLeave(void* data, struct wl_keyboard* keyboard, uint32_t serial, struct wl_surface* surface)
{
    fprintf(stderr, "wayland-input-probe: keyboard left\n");
}

static void keyboardKey(void* data, struct wl_keyboard* keyboard, uint32_t serial, uint32_t time, uint32_t key, uint32_t state)
{
    if (state == WL_KEYBOARD_KEY_STATE_PRESSED)
        fprintf(stderr, "wayland-input-probe: key press %u\n", key);
}

static void keyboardModifiers(void* data, struct wl_keyboard* keyboard, uint32_t serial, uint32_t depressed, uint32_t latched, uint32_t locked, uint32_t group)
{
}

static void keyboardRepeatInfo(void* data, struct wl_keyboard* keyboard, int32_t rate, int32_t delay)
{
}

static const struct wl_keyboard_listener keyboardListener = {
    .keymap      = keyboardKeymap,
    .enter       = keyboardEnter,
    .leave       = keyboardLeave,
    .key         = keyboardKey,
    .modifiers   = keyboardModifiers,
    .repeat_info = keyboardRepeatInfo,
};

static void relativeMotion(void* data, struct zwp_relative_pointer_v1* relative, uint32_t timeHigh, uint32_t timeLow, wl_fixed_t dx, wl_fixed_t dy,
                           wl_fixed_t rawDx, wl_fixed_t rawDy)
{
    fprintf(stderr, "wayland-input-probe: relative motion\n");
}

static const struct zwp_relative_pointer_v1_listener relativeListener = {
    .relative_motion = relativeMotion,
};

static void pointerLocked(void* data, struct zwp_locked_pointer_v1* lock)
{
    struct probe* probe = data;
    probe->holding      = 1;
    fprintf(stderr, "wayland-input-probe: holds the pointer\n");
}

static void pointerUnlocked(void* data, struct zwp_locked_pointer_v1* lock)
{
    fprintf(stderr, "wayland-input-probe: lost the pointer\n");
}

static const struct zwp_locked_pointer_v1_listener lockListener = {
    .locked   = pointerLocked,
    .unlocked = pointerUnlocked,
};

static void seatCapabilities(void* data, struct wl_seat* seat, uint32_t capabilities)
{
    struct probe* probe = data;
    if ((capabilities & WL_SEAT_CAPABILITY_POINTER) && !probe->pointer)
    {
        probe->pointer = wl_seat_get_pointer(seat);
        wl_pointer_add_listener(probe->pointer, &pointerListener, probe);
    }
    if ((capabilities & WL_SEAT_CAPABILITY_KEYBOARD) && !probe->keyboard)
    {
        probe->keyboard = wl_seat_get_keyboard(seat);
        wl_keyboard_add_listener(probe->keyboard, &keyboardListener, probe);
    }
}

static void seatName(void* data, struct wl_seat* seat, const char* name)
{
}

static const struct wl_seat_listener seatListener = {
    .capabilities = seatCapabilities,
    .name         = seatName,
};

static void shellPing(void* data, struct xdg_wm_base* shell, uint32_t serial)
{
    xdg_wm_base_pong(shell, serial);
}

static const struct xdg_wm_base_listener shellListener = {
    .ping = shellPing,
};

static void surfaceConfigure(void* data, struct xdg_surface* surface, uint32_t serial)
{
    struct probe* probe = data;
    xdg_surface_ack_configure(surface, serial);
    probe->configured = 1;
}

static const struct xdg_surface_listener surfaceListener = {
    .configure = surfaceConfigure,
};

static void toplevelConfigure(void* data, struct xdg_toplevel* toplevel, int32_t width, int32_t height, struct wl_array* states)
{
}

static void toplevelClose(void* data, struct xdg_toplevel* toplevel)
{
}

static const struct xdg_toplevel_listener toplevelListener = {
    .configure = toplevelConfigure,
    .close     = toplevelClose,
};

static void registryGlobal(void* data, struct wl_registry* registry, uint32_t name, const char* interface, uint32_t version)
{
    struct probe* probe = data;
    if (strcmp(interface, wl_compositor_interface.name) == 0)
        probe->compositor = wl_registry_bind(registry, name, &wl_compositor_interface, 4);
    else if (strcmp(interface, xdg_wm_base_interface.name) == 0)
        probe->shell = wl_registry_bind(registry, name, &xdg_wm_base_interface, 1);
    else if (strcmp(interface, wl_seat_interface.name) == 0 && !probe->seat)
        probe->seat = wl_registry_bind(registry, name, &wl_seat_interface, version < 5 ? version : 5);
    else if (strcmp(interface, zwp_pointer_constraints_v1_interface.name) == 0)
        probe->constraints = wl_registry_bind(registry, name, &zwp_pointer_constraints_v1_interface, 1);
    else if (strcmp(interface, zwp_relative_pointer_manager_v1_interface.name) == 0)
        probe->relativeManager = wl_registry_bind(registry, name, &zwp_relative_pointer_manager_v1_interface, 1);
}

static void registryGlobalRemove(void* data, struct wl_registry* registry, uint32_t name)
{
}

static const struct wl_registry_listener registryListener = {
    .global        = registryGlobal,
    .global_remove = registryGlobalRemove,
};

int main(int argc, char** argv)
{
    char*               end    = NULL;
    const unsigned long frames = argc >= 2 ? strtoul(argv[1], &end, 10) : 0;
    const int           lock   = argc == 3 && strcmp(argv[2], "lock") == 0;
    if (argc < 2 || argc > 3 || (argc == 3 && !lock) || !end || *end != '\0' || frames < 8 || frames > 100000)
        return fail("usage: wayland-input-probe <presents, 8 to 100000> [lock]");

    struct wl_display* display = wl_display_connect(NULL);
    if (!display)
        return fail("no Wayland display");
    struct probe        probe    = {0};
    struct wl_registry* registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &registryListener, &probe);
    if (wl_display_roundtrip(display) < 0 || !probe.compositor || !probe.shell || !probe.seat)
        return fail("the compositor offers no wl_compositor, xdg_wm_base or wl_seat");
    if (!probe.relativeManager || (lock && !probe.constraints))
        return fail("the compositor offers no relative pointer or no pointer constraints");
    xdg_wm_base_add_listener(probe.shell, &shellListener, &probe);
    wl_seat_add_listener(probe.seat, &seatListener, &probe);
    if (wl_display_roundtrip(display) < 0 || !probe.pointer || !probe.keyboard)
        return fail("the seat has no pointer or no keyboard");

    struct wl_surface*  surface  = wl_compositor_create_surface(probe.compositor);
    struct xdg_surface* window   = xdg_wm_base_get_xdg_surface(probe.shell, surface);
    struct xdg_toplevel* toplevel = xdg_surface_get_toplevel(window);
    xdg_surface_add_listener(window, &surfaceListener, &probe);
    xdg_toplevel_add_listener(toplevel, &toplevelListener, &probe);
    xdg_toplevel_set_title(toplevel, "wayland-input-probe");
    xdg_toplevel_set_app_id(toplevel, "wayland-input-probe");
    struct zwp_relative_pointer_v1* relative = zwp_relative_pointer_manager_v1_get_relative_pointer(probe.relativeManager, probe.pointer);
    zwp_relative_pointer_v1_add_listener(relative, &relativeListener, &probe);
    if (lock)
    {
        struct zwp_locked_pointer_v1* held =
            zwp_pointer_constraints_v1_lock_pointer(probe.constraints, surface, probe.pointer, NULL, ZWP_POINTER_CONSTRAINTS_V1_LIFETIME_PERSISTENT);
        zwp_locked_pointer_v1_add_listener(held, &lockListener, &probe);
    }
    wl_surface_commit(surface);
    while (!probe.configured)
        if (wl_display_dispatch(display) < 0)
            return fail("the compositor went away before it configured the window");

    struct clear_presenter presenter = {0};
    if (presenterInstance(&presenter, "wayland-input-probe", VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME) != 0)
        return 1;
    const VkWaylandSurfaceCreateInfoKHR surfaceInfo = {.sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR, .display = display, .surface = surface};
    if (vkCreateWaylandSurfaceKHR(presenter.instance, &surfaceInfo, NULL, &presenter.surface) != VK_SUCCESS)
        return fail("vkCreateWaylandSurfaceKHR failed");
    if (presenterStart(&presenter, (VkExtent2D){WINDOW_WIDTH, WINDOW_HEIGHT}) != 0)
        return 1;
    for (unsigned long frame = 0; frame < frames; frame++)
    {
        if (wl_display_roundtrip(display) < 0)
            return fail("the compositor went away");
        if (presenterFrame(&presenter, frame) != 0)
            return 1;
    }
    vkDeviceWaitIdle(presenter.device);
    fprintf(stderr, "wayland-input-probe: done after %lu presents%s\n", frames, probe.holding ? ", holding the pointer" : ", never holding the pointer");
    presenterStop(&presenter);
    wl_display_disconnect(display);
    return 0;
}
