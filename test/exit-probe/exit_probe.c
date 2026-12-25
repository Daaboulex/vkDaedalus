#define _POSIX_C_SOURCE 200809L
#define VK_USE_PLATFORM_XLIB_KHR
#include "../clear-presenter/clear_presenter.h"

#include <X11/Xlib.h>
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
#include <time.h>

static struct clear_presenter presenter;
static atomic_ulong           presented;
static atomic_int             refused;

static int fail(const char* why)
{
    fprintf(stderr, "exit-probe: %s\n", why);
    return 1;
}

static void* presentWhileTheProcessEnds(void* unused)
{
    (void)unused;
    for (unsigned long frame = 0; presenterFrame(&presenter, frame) == 0; frame++)
        atomic_fetch_add(&presented, 1);
    atomic_store(&refused, 1);
    return NULL;
}

static void cleanUpAfterMain(void)
{
    if (presenter.swapchain == VK_NULL_HANDLE)
        return;
    vkDeviceWaitIdle(presenter.device);
    presenterStop(&presenter);
    fprintf(stderr, "exit-probe: destroyed its swapchain and device after main returned\n");
}

int main(int argc, char** argv)
{
    char*               end      = NULL;
    const unsigned long frames   = argc == 3 ? strtoul(argv[1], &end, 10) : 0;
    const int           leaves   = argc == 3 && strcmp(argv[2], "leaves") == 0;
    const int           presents = argc == 3 && strcmp(argv[2], "presents") == 0;
    const int           cleans   = argc == 3 && strcmp(argv[2], "cleans") == 0;
    if (argc != 3 || !end || *end != '\0' || frames < 1 || frames > 100000 || leaves + presents + cleans != 1)
        return fail("usage: exit-probe <presents, 1 to 100000> <leaves|presents|cleans>");
    if (cleans && atexit(cleanUpAfterMain) != 0)
        return fail("atexit failed");

    XInitThreads();
    Display* display = XOpenDisplay(NULL);
    if (!display)
        return fail("no X11 display");
    const Window window = XCreateSimpleWindow(display, DefaultRootWindow(display), 0, 0, 320, 240, 0, 0, 0);
    XStoreName(display, window, "exit-probe");
    XMapWindow(display, window);
    XSync(display, False);

    if (presenterInstance(&presenter, "exit-probe", VK_KHR_XLIB_SURFACE_EXTENSION_NAME) != 0)
        return 1;
    const VkXlibSurfaceCreateInfoKHR surfaceInfo = {.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR, .dpy = display, .window = window};
    if (vkCreateXlibSurfaceKHR(presenter.instance, &surfaceInfo, NULL, &presenter.surface) != VK_SUCCESS)
        return fail("vkCreateXlibSurfaceKHR failed");
    if (presenterStart(&presenter, (VkExtent2D){320, 240}) != 0)
        return 1;

    if (presents)
    {
        pthread_t renderer;
        if (pthread_create(&renderer, NULL, presentWhileTheProcessEnds, NULL) != 0)
            return fail("pthread_create failed");
        const struct timespec pause = {.tv_nsec = 1000000};
        while (atomic_load(&presented) < frames && !atomic_load(&refused))
            nanosleep(&pause, NULL);
        if (atomic_load(&refused))
            return 1;
    }
    else
        for (unsigned long frame = 0; frame < frames; frame++)
            if (presenterFrame(&presenter, frame) != 0)
                return 1;
    fprintf(stderr, "exit-probe: calls exit with its swapchain alive\n");
    exit(0);
}
