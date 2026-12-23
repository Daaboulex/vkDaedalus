#include <X11/Xlib.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    char *end = NULL;
    Window window = argc == 2 ? strtoul(argv[1], &end, 0) : 0;
    if (argc != 2 || end == argv[1] || *end != '\0')
    {
        fprintf(stderr, "usage: close-window <window id>\n");
        return 2;
    }

    Display *display = XOpenDisplay(NULL);
    if (display == NULL)
    {
        fprintf(stderr, "close-window: the display did not open\n");
        return 1;
    }

    XEvent event = {0};
    event.xclient.type = ClientMessage;
    event.xclient.window = window;
    event.xclient.message_type = XInternAtom(display, "WM_PROTOCOLS", False);
    event.xclient.format = 32;
    event.xclient.data.l[0] = (long)XInternAtom(display, "WM_DELETE_WINDOW", False);
    event.xclient.data.l[1] = CurrentTime;

    if (XSendEvent(display, window, False, NoEventMask, &event) == 0)
    {
        fprintf(stderr, "close-window: the close request could not be sent\n");
        XCloseDisplay(display);
        return 1;
    }
    XSync(display, False);
    XCloseDisplay(display);
    return 0;
}
