#define VK_USE_PLATFORM_XLIB_KHR
#include "../clear-presenter/clear_presenter.h"

#include <X11/Xlib.h>
#include <X11/extensions/XInput2.h>

#include <string.h>

enum
{
    WINE_XI_MAJOR = 2,
    WINE_XI_MINOR = 2
};

static int fail(const char* why)
{
    fprintf(stderr, "x11-input-probe: %s\n", why);
    return 1;
}

static Bool anyEvent(Display* display, XEvent* event, XPointer unused)
{
    return True;
}

static void report(Display* display, int xinput, XEvent* event)
{
    if (event->type == KeyPress)
        fprintf(stderr, "x11-input-probe: key press %u\n", event->xkey.keycode);
    else if (event->type == ButtonPress)
        fprintf(stderr, "x11-input-probe: button press %u\n", event->xbutton.button);
    else if (event->type == MotionNotify)
        fprintf(stderr, "x11-input-probe: motion %d %d\n", event->xmotion.x, event->xmotion.y);
    else if (event->type == GenericEvent && event->xcookie.extension == xinput && XGetEventData(display, &event->xcookie))
    {
        if (event->xcookie.evtype == XI_RawMotion)
            fprintf(stderr, "x11-input-probe: raw motion\n");
        else if (event->xcookie.evtype == XI_RawButtonPress)
            fprintf(stderr, "x11-input-probe: raw button press %d\n", ((const XIRawEvent*)event->xcookie.data)->detail);
        else if (event->xcookie.evtype == XI_RawKeyPress)
            fprintf(stderr, "x11-input-probe: raw key press %d\n", ((const XIRawEvent*)event->xcookie.data)->detail);
        XFreeEventData(display, &event->xcookie);
    }
}

int main(int argc, char** argv)
{
    char*               end    = NULL;
    const unsigned long frames   = argc >= 2 ? strtoul(argv[1], &end, 10) : 0;
    const int           recenter = argc == 3 && strcmp(argv[2], "recenter") == 0;
    if (argc < 2 || argc > 3 || (argc == 3 && !recenter) || !end || *end != '\0' || frames < 8 || frames > 100000)
        return fail("usage: x11-input-probe <presents, 8 to 100000> [recenter]");

    Display* display = XOpenDisplay(NULL);
    if (!display)
        return fail("no X11 display");
    const Window         root       = DefaultRootWindow(display);
    XSetWindowAttributes attributes = {.event_mask = KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | ExposureMask};
    const Window window = XCreateWindow(display, root, 0, 0, 640, 480, 0, CopyFromParent, InputOutput, CopyFromParent, CWEventMask, &attributes);
    XStoreName(display, window, "x11-input-probe");
    XMapWindow(display, window);

    int xinput = 0, firstEvent = 0, firstError = 0, major = WINE_XI_MAJOR, minor = WINE_XI_MINOR;
    if (!XQueryExtension(display, "XInputExtension", &xinput, &firstEvent, &firstError) || XIQueryVersion(display, &major, &minor) != Success)
        return fail("no XInput2 on the display");
    unsigned char rawMask[XIMaskLen(XI_LASTEVENT)] = {0};
    XISetMask(rawMask, XI_RawMotion);
    XISetMask(rawMask, XI_RawButtonPress);
    XISetMask(rawMask, XI_RawKeyPress);
    XIEventMask selection = {.deviceid = XIAllMasterDevices, .mask_len = sizeof(rawMask), .mask = rawMask};
    XISelectEvents(display, root, &selection, 1);
    XFlush(display);

    struct clear_presenter presenter = {0};
    if (presenterInstance(&presenter, "x11-input-probe", VK_KHR_XLIB_SURFACE_EXTENSION_NAME) != 0)
        return 1;
    const VkXlibSurfaceCreateInfoKHR surfaceInfo = {.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR, .dpy = display, .window = window};
    if (vkCreateXlibSurfaceKHR(presenter.instance, &surfaceInfo, NULL, &presenter.surface) != VK_SUCCESS)
        return fail("vkCreateXlibSurfaceKHR failed");
    if (presenterStart(&presenter, (VkExtent2D){640, 480}) != 0)
        return 1;
    int holding = 0, seenX = -1, seenY = -1;
    for (unsigned long frame = 0; frame < frames; frame++)
    {
        if (!holding
            && XGrabPointer(display, window, False, ButtonPressMask | ButtonReleaseMask | PointerMotionMask, GrabModeAsync, GrabModeAsync, window, None,
                            CurrentTime) == GrabSuccess)
        {
            holding = 1;
            fprintf(stderr, "x11-input-probe: holds the pointer\n");
        }
        for (XEvent event; XCheckIfEvent(display, &event, anyEvent, NULL);)
            report(display, xinput, &event);
        Window       rootSeen = None, child = None;
        int          x = 0, y = 0, windowX = 0, windowY = 0;
        unsigned int buttonsHeld = 0;
        if (XQueryPointer(display, root, &rootSeen, &child, &x, &y, &windowX, &windowY, &buttonsHeld) && (x != seenX || y != seenY))
        {
            if (seenX >= 0)
                fprintf(stderr, "x11-input-probe: pointer moved %d %d\n", x, y);
            seenX = x;
            seenY = y;
        }
        if (recenter)
        {
            XWarpPointer(display, None, window, 0, 0, 0, 0, 320, 240);
            Window       warpedRoot = None, warpedChild = None;
            int          warpedX = 0, warpedY = 0, warpedWindowX = 0, warpedWindowY = 0;
            unsigned int warpedButtons = 0;
            if (XQueryPointer(display, root, &warpedRoot, &warpedChild, &warpedX, &warpedY, &warpedWindowX, &warpedWindowY, &warpedButtons))
            {
                seenX = warpedX;
                seenY = warpedY;
            }
        }
        if (presenterFrame(&presenter, frame) != 0)
            return 1;
    }
    vkDeviceWaitIdle(presenter.device);
    fprintf(stderr, "x11-input-probe: done after %lu presents%s\n", frames, holding ? ", holding the pointer" : ", never holding the pointer");
    presenterStop(&presenter);
    XCloseDisplay(display);
    return 0;
}
