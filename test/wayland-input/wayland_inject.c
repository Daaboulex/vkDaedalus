#define _GNU_SOURCE
#include "fake-input-client-protocol.h"
#include "virtual-keyboard-unstable-v1-client-protocol.h"
#include "wlr-virtual-pointer-unstable-v1-client-protocol.h"

#include <linux/input-event-codes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>

enum
{
    EVDEV_OFFSET = 8,
    WHEEL_STEP   = 15
};

struct injector
{
    struct wl_display*                      display;
    struct wl_seat*                         seat;
    struct zwp_virtual_keyboard_manager_v1* keyboards;
    struct zwlr_virtual_pointer_manager_v1* pointers;
    struct org_kde_kwin_fake_input*         fake;
    struct zwp_virtual_keyboard_v1*         keyboard;
    struct zwlr_virtual_pointer_v1*         pointer;
    struct xkb_keymap*                      keymap;
    struct xkb_state*                       state;
    uint32_t                                width;
    uint32_t                                height;
};

static int fail(const char* why)
{
    fprintf(stderr, "wayland-inject: %s\n", why);
    return 1;
}

static uint32_t now(void)
{
    struct timespec at;
    clock_gettime(CLOCK_MONOTONIC, &at);
    return (uint32_t)(at.tv_sec * 1000 + at.tv_nsec / 1000000);
}

static void sendKey(struct injector* injector, xkb_keycode_t code, int pressed)
{
    if (!injector->keyboard)
    {
        org_kde_kwin_fake_input_keyboard_key(injector->fake, code - EVDEV_OFFSET, pressed);
        return;
    }
    zwp_virtual_keyboard_v1_key(injector->keyboard, now(), code - EVDEV_OFFSET, pressed);
    xkb_state_update_key(injector->state, code, pressed ? XKB_KEY_DOWN : XKB_KEY_UP);
    zwp_virtual_keyboard_v1_modifiers(injector->keyboard, xkb_state_serialize_mods(injector->state, XKB_STATE_MODS_DEPRESSED),
                                      xkb_state_serialize_mods(injector->state, XKB_STATE_MODS_LATCHED),
                                      xkb_state_serialize_mods(injector->state, XKB_STATE_MODS_LOCKED),
                                      xkb_state_serialize_layout(injector->state, XKB_STATE_LAYOUT_EFFECTIVE));
}

static int findKey(const struct injector* injector, xkb_keysym_t wanted, xkb_keycode_t* code, xkb_level_index_t* level)
{
    const xkb_keycode_t first = xkb_keymap_min_keycode(injector->keymap), last = xkb_keymap_max_keycode(injector->keymap);
    for (xkb_level_index_t at = 0; at < 2; at++)
        for (xkb_keycode_t key = first; key <= last; key++)
        {
            const xkb_keysym_t* syms  = NULL;
            const int           count = xkb_keymap_key_get_syms_by_level(injector->keymap, key, 0, at, &syms);
            if (count == 1 && syms[0] == wanted)
            {
                *code  = key;
                *level = at;
                return 1;
            }
        }
    return 0;
}

static int key(struct injector* injector, int pressed, const char* name)
{
    xkb_keysym_t sym = xkb_keysym_from_name(name, XKB_KEYSYM_NO_FLAGS);
    if (sym == XKB_KEY_NoSymbol && strlen(name) == 1)
        sym = xkb_utf32_to_keysym((uint32_t)(unsigned char)name[0]);
    xkb_keycode_t     code = 0, shift = 0;
    xkb_level_index_t level = 0, shiftLevel = 0;
    if (sym == XKB_KEY_NoSymbol || !findKey(injector, sym, &code, &level))
        return fail("the layout has no key for a name it was sent");
    if (level == 1 && !findKey(injector, XKB_KEY_Shift_L, &shift, &shiftLevel))
        return fail("the layout has no left shift key");
    if (level == 1 && pressed)
        sendKey(injector, shift, 1);
    sendKey(injector, code, pressed);
    if (level == 1 && !pressed)
        sendKey(injector, shift, 0);
    return 0;
}

static void pointerTo(struct injector* injector, uint32_t x, uint32_t y)
{
    if (!injector->pointer)
    {
        org_kde_kwin_fake_input_pointer_motion_absolute(injector->fake, wl_fixed_from_int((int)x), wl_fixed_from_int((int)y));
        return;
    }
    zwlr_virtual_pointer_v1_motion_absolute(injector->pointer, now(), x, y, injector->width, injector->height);
    zwlr_virtual_pointer_v1_frame(injector->pointer);
}

static void pointerBy(struct injector* injector, int dx, int dy)
{
    if (!injector->pointer)
    {
        org_kde_kwin_fake_input_pointer_motion(injector->fake, wl_fixed_from_int(dx), wl_fixed_from_int(dy));
        return;
    }
    zwlr_virtual_pointer_v1_motion(injector->pointer, now(), wl_fixed_from_int(dx), wl_fixed_from_int(dy));
    zwlr_virtual_pointer_v1_frame(injector->pointer);
}

static int button(struct injector* injector, int pressed, int number)
{
    static const uint32_t codes[] = {BTN_LEFT, BTN_MIDDLE, BTN_RIGHT};
    if (number < 1 || number > 3)
        return fail("a button is 1, 2 or 3");
    if (!injector->pointer)
    {
        org_kde_kwin_fake_input_button(injector->fake, codes[number - 1], pressed);
        return 0;
    }
    zwlr_virtual_pointer_v1_button(injector->pointer, now(), codes[number - 1], pressed);
    zwlr_virtual_pointer_v1_frame(injector->pointer);
    return 0;
}

static void wheel(struct injector* injector, int steps)
{
    if (!injector->pointer)
    {
        org_kde_kwin_fake_input_axis(injector->fake, WL_POINTER_AXIS_VERTICAL_SCROLL, wl_fixed_from_int(WHEEL_STEP * steps));
        return;
    }
    zwlr_virtual_pointer_v1_axis_source(injector->pointer, WL_POINTER_AXIS_SOURCE_WHEEL);
    zwlr_virtual_pointer_v1_axis_discrete(injector->pointer, now(), WL_POINTER_AXIS_VERTICAL_SCROLL, wl_fixed_from_int(WHEEL_STEP * steps), steps);
    zwlr_virtual_pointer_v1_frame(injector->pointer);
}

static int uploadKeymap(struct injector* injector)
{
    char* const  text = xkb_keymap_get_as_string(injector->keymap, XKB_KEYMAP_FORMAT_TEXT_V1);
    const size_t size = text ? strlen(text) + 1 : 0;
    const int    fd   = text ? memfd_create("wayland-inject-keymap", MFD_CLOEXEC) : -1;
    if (fd < 0 || write(fd, text, size) != (ssize_t)size)
        return fail("the keymap could not be handed to the compositor");
    zwp_virtual_keyboard_v1_keymap(injector->keyboard, WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1, fd, (uint32_t)size);
    close(fd);
    free(text);
    return 0;
}

static void registryGlobal(void* data, struct wl_registry* registry, uint32_t name, const char* interface, uint32_t version)
{
    struct injector* injector = data;
    if (strcmp(interface, wl_seat_interface.name) == 0 && !injector->seat)
        injector->seat = wl_registry_bind(registry, name, &wl_seat_interface, 1);
    else if (strcmp(interface, zwp_virtual_keyboard_manager_v1_interface.name) == 0)
        injector->keyboards = wl_registry_bind(registry, name, &zwp_virtual_keyboard_manager_v1_interface, 1);
    else if (strcmp(interface, zwlr_virtual_pointer_manager_v1_interface.name) == 0)
        injector->pointers = wl_registry_bind(registry, name, &zwlr_virtual_pointer_manager_v1_interface, 1);
    else if (strcmp(interface, org_kde_kwin_fake_input_interface.name) == 0 && version >= 4)
        injector->fake = wl_registry_bind(registry, name, &org_kde_kwin_fake_input_interface, 4);
}

static void registryGlobalRemove(void* data, struct wl_registry* registry, uint32_t name)
{
}

static const struct wl_registry_listener registryListener = {
    .global        = registryGlobal,
    .global_remove = registryGlobalRemove,
};

static int obey(struct injector* injector, const char* line)
{
    char word[16] = "", name[64] = "";
    int  a = 0, b = 0;
    if (sscanf(line, "key %15s %63s", word, name) == 2 && (strcmp(word, "down") == 0 || strcmp(word, "up") == 0))
        return key(injector, strcmp(word, "down") == 0, name);
    if (sscanf(line, "button %15s %d", word, &a) == 2 && (strcmp(word, "down") == 0 || strcmp(word, "up") == 0))
        return button(injector, strcmp(word, "down") == 0, a);
    if (sscanf(line, "to %d %d", &a, &b) == 2 && a >= 0 && b >= 0)
    {
        pointerTo(injector, (uint32_t)a, (uint32_t)b);
        return 0;
    }
    if (sscanf(line, "by %d %d", &a, &b) == 2)
    {
        pointerBy(injector, a, b);
        return 0;
    }
    if (sscanf(line, "wheel %d", &a) == 1)
    {
        wheel(injector, a);
        return 0;
    }
    return fail("a line is: key down|up <name>, button down|up <1 to 3>, to <x> <y>, by <dx> <dy> or wheel <steps>");
}

int main(int argc, char** argv)
{
    struct injector injector = {0};
    if (argc != 4 || sscanf(argv[2], "%u", &injector.width) != 1 || sscanf(argv[3], "%u", &injector.height) != 1 || !injector.width || !injector.height)
        return fail("usage: wayland-inject <xkb layout> <output width> <output height>, then lines on stdin");
    struct xkb_context* const   context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    const struct xkb_rule_names names   = {.layout = argv[1]};
    injector.keymap                     = context ? xkb_keymap_new_from_names(context, &names, XKB_KEYMAP_COMPILE_NO_FLAGS) : NULL;
    injector.state                      = injector.keymap ? xkb_state_new(injector.keymap) : NULL;
    if (!injector.state)
        return fail("xkbcommon has no such layout");

    injector.display = wl_display_connect(NULL);
    if (!injector.display)
        return fail("no Wayland display");
    struct wl_registry* registry = wl_display_get_registry(injector.display);
    wl_registry_add_listener(registry, &registryListener, &injector);
    if (wl_display_roundtrip(injector.display) < 0)
        return fail("the compositor went away");
    const char* through = "KWin's fake input";
    if (injector.keyboards && injector.pointers && injector.seat)
    {
        through           = "a virtual keyboard and pointer";
        injector.keyboard = zwp_virtual_keyboard_manager_v1_create_virtual_keyboard(injector.keyboards, injector.seat);
        injector.pointer  = zwlr_virtual_pointer_manager_v1_create_virtual_pointer(injector.pointers, injector.seat);
        if (uploadKeymap(&injector) != 0)
            return 1;
    }
    else if (injector.fake)
        org_kde_kwin_fake_input_authenticate(injector.fake, "wayland-inject", "drives a test session");
    else
        return fail("the compositor offers neither a virtual keyboard and pointer nor KWin's fake input");
    if (wl_display_roundtrip(injector.display) < 0)
        return fail("the compositor refused the input devices");
    fprintf(stderr, "wayland-inject: ready through %s\n", through);

    char*  line = NULL;
    size_t room = 0;
    while (getline(&line, &room, stdin) > 0)
    {
        line[strcspn(line, "\n")] = '\0';
        if (obey(&injector, line) != 0)
            return 1;
        if (wl_display_roundtrip(injector.display) < 0)
            return fail("the compositor went away");
        fprintf(stderr, "wayland-inject: sent %s\n", line);
    }
    free(line);
    wl_display_disconnect(injector.display);
    return 0;
}
