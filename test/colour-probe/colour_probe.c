#define VK_USE_PLATFORM_WAYLAND_KHR
#define VK_USE_PLATFORM_XCB_KHR
#include <vulkan/vulkan.h>
#include <wayland-client.h>
#include <xcb/xcb.h>

#include "xdg-shell-client-protocol.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum
{
    PROBE_SKIPPED = 77,
    WIDTH         = 1280,
    HEIGHT        = 720,
    PATCH_SIDE    = 192,
    PATCH_STEP    = 208,
    PATCH_PER_ROW = 5,
    PATCH_LEFT    = 48,
    PATCH_TOP     = 48,
    EDGE_SIDE     = 192,
    EDGE_STEP     = 256,
    EDGE_TOP      = 464
};

typedef struct
{
    const char* name;
    VkFormat    format;
    int         extended;
} NamedFormat;

typedef struct
{
    const char*     name;
    VkColorSpaceKHR space;
    int             extended;
} NamedSpace;

typedef struct
{
    const char* name;
    float       rgb[3];
    int         extendedOnly;
} Patch;

typedef struct
{
    const char* name;
    float       low, high;
    int         extendedOnly;
} Edge;

static const NamedFormat formats[] = {
    {"b8g8r8a8", VK_FORMAT_B8G8R8A8_UNORM, 0},
    {"b8g8r8a8-srgb", VK_FORMAT_B8G8R8A8_SRGB, 0},
    {"a2b10g10r10", VK_FORMAT_A2B10G10R10_UNORM_PACK32, 0},
    {"a2r10g10b10", VK_FORMAT_A2R10G10B10_UNORM_PACK32, 0},
    {"r16g16b16a16f", VK_FORMAT_R16G16B16A16_SFLOAT, 1},
};

static const NamedSpace spaces[] = {
    {"srgb", VK_COLOR_SPACE_SRGB_NONLINEAR_KHR, 0},
    {"hdr10", VK_COLOR_SPACE_HDR10_ST2084_EXT, 0},
    {"scrgb", VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT, 1},
};

static const Patch patches[] = {
    {"quarter", {0.25f, 0.25f, 0.25f}, 0}, {"half", {0.5f, 0.5f, 0.5f}, 0},     {"three-quarters", {0.75f, 0.75f, 0.75f}, 0},
    {"one", {1.0f, 1.0f, 1.0f}, 0},        {"tint", {0.75f, 0.5f, 0.25f}, 0},   {"two", {2.0f, 2.0f, 2.0f}, 1},
    {"four", {4.0f, 4.0f, 4.0f}, 1},       {"wide", {1.5f, -0.125f, 0.25f}, 1},
};

static const Edge edges[] = {
    {"edge", 0.25f, 0.75f, 0},
    {"bright-edge", 1.0f, 3.0f, 1},
};

static int fail(const char* why)
{
    fprintf(stderr, "colour-probe: %s\n", why);
    return 1;
}

static uint16_t halfOf(float value)
{
    if (value == 0.0f)
        return 0;
    const uint16_t sign = value < 0.0f ? 0x8000 : 0;
    int            exponent;
    const float    fraction = frexpf(fabsf(value), &exponent);
    if (exponent > 16)
        return (uint16_t) (sign | 0x7BFF);
    if (exponent < -13)
        return sign;
    return (uint16_t) (sign | ((exponent + 14) << 10) | ((int) lrintf(fraction * 2048.0f) - 1024));
}

static void encode(VkFormat format, const float rgb[3], unsigned char* texel)
{
    uint32_t packed;
    uint16_t wide[4];
    switch (format)
    {
        case VK_FORMAT_B8G8R8A8_UNORM:
        case VK_FORMAT_B8G8R8A8_SRGB:
            texel[0] = (unsigned char) lrintf(rgb[2] * 255.0f);
            texel[1] = (unsigned char) lrintf(rgb[1] * 255.0f);
            texel[2] = (unsigned char) lrintf(rgb[0] * 255.0f);
            texel[3] = 255;
            return;
        case VK_FORMAT_A2B10G10R10_UNORM_PACK32:
            packed = 3u << 30 | (uint32_t) lrintf(rgb[2] * 1023.0f) << 20 | (uint32_t) lrintf(rgb[1] * 1023.0f) << 10 | (uint32_t) lrintf(rgb[0] * 1023.0f);
            memcpy(texel, &packed, 4);
            return;
        case VK_FORMAT_A2R10G10B10_UNORM_PACK32:
            packed = 3u << 30 | (uint32_t) lrintf(rgb[0] * 1023.0f) << 20 | (uint32_t) lrintf(rgb[1] * 1023.0f) << 10 | (uint32_t) lrintf(rgb[2] * 1023.0f);
            memcpy(texel, &packed, 4);
            return;
        default:
            for (int c = 0; c < 3; c++)
                wide[c] = halfOf(rgb[c]);
            wide[3] = halfOf(1.0f);
            memcpy(texel, wide, 8);
            return;
    }
}

static void fill(unsigned char* frame, uint32_t bytes, VkFormat format, int left, int top, int side, const float low[3], const float high[3])
{
    for (int y = 0; y < side; y++)
        for (int x = 0; x < side; x++)
            encode(format, x > y ? high : low, frame + ((size_t) (top + y) * WIDTH + (size_t) (left + x)) * bytes);
}

static void drawPattern(unsigned char* frame, uint32_t bytes, const NamedFormat* format, const NamedSpace* space)
{
    const int extended = format->extended && space->extended;
    int at = 0;
    for (size_t i = 0; i < sizeof(patches) / sizeof(patches[0]); i++)
    {
        if (patches[i].extendedOnly && !extended)
            continue;
        const int left = PATCH_LEFT + at % PATCH_PER_ROW * PATCH_STEP;
        const int top  = PATCH_TOP + at / PATCH_PER_ROW * PATCH_STEP;
        at++;
        fill(frame, bytes, format->format, left, top, PATCH_SIDE, patches[i].rgb, patches[i].rgb);
        printf("colour-probe: patch %s %d %d %d %d %.5f %.5f %.5f\n", patches[i].name, left, top, PATCH_SIDE, PATCH_SIDE, patches[i].rgb[0],
               patches[i].rgb[1], patches[i].rgb[2]);
    }
    at = 0;
    for (size_t i = 0; i < sizeof(edges) / sizeof(edges[0]); i++)
    {
        if (edges[i].extendedOnly && !extended)
            continue;
        const int   left    = PATCH_LEFT + at++ * EDGE_STEP;
        const float low[3]  = {edges[i].low, edges[i].low, edges[i].low};
        const float high[3] = {edges[i].high, edges[i].high, edges[i].high};
        fill(frame, bytes, format->format, left, EDGE_TOP, EDGE_SIDE, low, high);
        printf("colour-probe: edge %s %d %d %d %d %.5f %.5f\n", edges[i].name, left, EDGE_TOP, EDGE_SIDE, EDGE_SIDE, edges[i].low, edges[i].high);
    }
}

typedef struct
{
    struct wl_compositor* compositor;
    struct xdg_wm_base*   shell;
    int                   configured;
} Globals;

static void onGlobal(void* data, struct wl_registry* registry, uint32_t name, const char* interface, uint32_t version)
{
    Globals* globals = data;
    (void) version;
    if (!strcmp(interface, wl_compositor_interface.name))
        globals->compositor = wl_registry_bind(registry, name, &wl_compositor_interface, 4);
    else if (!strcmp(interface, xdg_wm_base_interface.name))
        globals->shell = wl_registry_bind(registry, name, &xdg_wm_base_interface, 1);
}

static void onGlobalRemoved(void* data, struct wl_registry* registry, uint32_t name)
{
    (void) data;
    (void) registry;
    (void) name;
}

static void onPing(void* data, struct xdg_wm_base* shell, uint32_t serial)
{
    (void) data;
    xdg_wm_base_pong(shell, serial);
}

static void onSurfaceConfigure(void* data, struct xdg_surface* surface, uint32_t serial)
{
    Globals* globals = data;
    xdg_surface_ack_configure(surface, serial);
    globals->configured = 1;
}

static void onToplevelConfigure(void* data, struct xdg_toplevel* toplevel, int32_t width, int32_t height, struct wl_array* states)
{
    (void) data;
    (void) toplevel;
    (void) width;
    (void) height;
    (void) states;
}

static void onToplevelClose(void* data, struct xdg_toplevel* toplevel)
{
    (void) data;
    (void) toplevel;
}

static const struct wl_registry_listener  registryListener = {onGlobal, onGlobalRemoved};
static const struct xdg_wm_base_listener  shellListener    = {onPing};
static const struct xdg_surface_listener  surfaceListener  = {onSurfaceConfigure};
static const struct xdg_toplevel_listener toplevelListener = {onToplevelConfigure, onToplevelClose};

int main(int argc, char** argv)
{
    const NamedFormat* format = NULL;
    const NamedSpace*  space  = NULL;
    if (argc >= 5)
    {
        for (size_t i = 0; i < sizeof(formats) / sizeof(formats[0]); i++)
            if (!strcmp(argv[1], formats[i].name))
                format = &formats[i];
        for (size_t i = 0; i < sizeof(spaces) / sizeof(spaces[0]); i++)
            if (!strcmp(argv[2], spaces[i].name))
                space = &spaces[i];
    }
    const int frames    = argc >= 5 ? atoi(argv[3]) : 0;
    const int pattern   = argc >= 5 && !strcmp(argv[4], "pattern");
    const int x11Window = argc == 6 && !strcmp(argv[5], "x11-window");
    if (!format || !space || frames <= 0 || (!pattern && strcmp(argv[4], "black")) || (argc == 6 && !x11Window) || argc > 6)
    {
        fprintf(stderr, "usage: colour-probe <b8g8r8a8|b8g8r8a8-srgb|a2b10g10r10|a2r10g10b10|r16g16b16a16f> <srgb|hdr10|scrgb> <frames> <pattern|black> [x11-window]\n"
                        "presents that many frames on a Wayland swapchain of that format and colour space: flat patches and diagonal edges of "
                        "stored channel values it lists, or black. With x11-window it also makes a Vulkan surface for an X11 window it never "
                        "presents to, as a game under gamescope's WSI layer has, so its input is read from X11.\n");
        return 2;
    }

    struct wl_display* display = wl_display_connect(NULL);
    if (!display)
        return fail("no Wayland display to connect to");
    Globals             globals  = {0};
    struct wl_registry* registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &registryListener, &globals);
    wl_display_roundtrip(display);
    if (!globals.compositor || !globals.shell)
        return fail("the compositor offers no wl_compositor or xdg_wm_base");
    xdg_wm_base_add_listener(globals.shell, &shellListener, NULL);
    struct wl_surface*   window   = wl_compositor_create_surface(globals.compositor);
    struct xdg_surface*  shellSurface = xdg_wm_base_get_xdg_surface(globals.shell, window);
    struct xdg_toplevel* toplevel = xdg_surface_get_toplevel(shellSurface);
    xdg_surface_add_listener(shellSurface, &surfaceListener, &globals);
    xdg_toplevel_add_listener(toplevel, &toplevelListener, NULL);
    xdg_toplevel_set_title(toplevel, "colour-probe");
    wl_surface_commit(window);
    while (!globals.configured)
        if (wl_display_roundtrip(display) < 0)
            return fail("the Wayland connection broke before the window was configured");

    const char*            extensions[4]  = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME, VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME,
                                             VK_KHR_XCB_SURFACE_EXTENSION_NAME};
    uint32_t               offeredCount   = 0;
    VkExtensionProperties* offered        = NULL;
    int                    hasColourSpace = 0;
    vkEnumerateInstanceExtensionProperties(NULL, &offeredCount, NULL);
    offered = calloc(offeredCount ? offeredCount : 1, sizeof(*offered));
    if (!offered || vkEnumerateInstanceExtensionProperties(NULL, &offeredCount, offered) != VK_SUCCESS)
        return fail("vkEnumerateInstanceExtensionProperties failed");
    for (uint32_t i = 0; i < offeredCount; i++)
        if (!strcmp(offered[i].extensionName, VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME))
            hasColourSpace = 1;
    free(offered);
    if (!hasColourSpace)
    {
        printf("colour-probe: skipped, this Vulkan has no VK_EXT_swapchain_colorspace\n");
        return PROBE_SKIPPED;
    }

    const VkApplicationInfo    app          = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "colour-probe", .apiVersion = VK_API_VERSION_1_1};
    const VkInstanceCreateInfo instanceInfo = {
        .sType                   = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo        = &app,
        .enabledExtensionCount   = x11Window ? 4 : 3,
        .ppEnabledExtensionNames = extensions,
    };
    VkInstance instance = VK_NULL_HANDLE;
    if (vkCreateInstance(&instanceInfo, NULL, &instance) != VK_SUCCESS)
        return fail("vkCreateInstance failed");

    const VkWaylandSurfaceCreateInfoKHR surfaceInfo = {.sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR, .display = display, .surface = window};
    VkSurfaceKHR                        surface     = VK_NULL_HANDLE;
    if (vkCreateWaylandSurfaceKHR(instance, &surfaceInfo, NULL, &surface) != VK_SUCCESS)
        return fail("vkCreateWaylandSurfaceKHR failed");

    xcb_connection_t* x11        = NULL;
    VkSurfaceKHR      x11Surface = VK_NULL_HANDLE;
    if (x11Window)
    {
        x11 = xcb_connect(NULL, NULL);
        if (xcb_connection_has_error(x11))
            return fail("no X11 display to connect to");
        const xcb_screen_t* screen = xcb_setup_roots_iterator(xcb_get_setup(x11)).data;
        const xcb_window_t  id     = xcb_generate_id(x11);
        xcb_create_window(x11, XCB_COPY_FROM_PARENT, id, screen->root, 0, 0, WIDTH, HEIGHT, 0, XCB_WINDOW_CLASS_INPUT_OUTPUT, screen->root_visual, 0, NULL);
        xcb_map_window(x11, id);
        xcb_flush(x11);
        const VkXcbSurfaceCreateInfoKHR x11Info = {.sType = VK_STRUCTURE_TYPE_XCB_SURFACE_CREATE_INFO_KHR, .connection = x11, .window = id};
        if (vkCreateXcbSurfaceKHR(instance, &x11Info, NULL, &x11Surface) != VK_SUCCESS)
            return fail("vkCreateXcbSurfaceKHR failed");
    }

    uint32_t         deviceCount = 8;
    VkPhysicalDevice devices[8];
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    uint32_t         family   = 0;
    if (vkEnumeratePhysicalDevices(instance, &deviceCount, devices) < VK_SUCCESS)
        return fail("vkEnumeratePhysicalDevices failed");
    for (uint32_t d = 0; d < deviceCount && physical == VK_NULL_HANDLE; d++)
    {
        uint32_t                familyCount = 16;
        VkQueueFamilyProperties families[16];
        vkGetPhysicalDeviceQueueFamilyProperties(devices[d], &familyCount, families);
        for (uint32_t f = 0; f < familyCount && physical == VK_NULL_HANDLE; f++)
        {
            VkBool32 presents = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(devices[d], f, surface, &presents);
            if (presents && (families[f].queueFlags & VK_QUEUE_GRAPHICS_BIT))
            {
                physical = devices[d];
                family   = f;
            }
        }
    }
    if (physical == VK_NULL_HANDLE)
        return fail("no device presents to the Wayland surface from a graphics queue");

    uint32_t            pairCount = 0;
    VkSurfaceFormatKHR* pairs     = NULL;
    int                 found     = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &pairCount, NULL);
    pairs = calloc(pairCount ? pairCount : 1, sizeof(*pairs));
    if (!pairs || vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &pairCount, pairs) != VK_SUCCESS)
        return fail("vkGetPhysicalDeviceSurfaceFormatsKHR failed");
    for (uint32_t i = 0; i < pairCount; i++)
        if (pairs[i].format == format->format && pairs[i].colorSpace == space->space)
            found = 1;
    free(pairs);
    VkSurfaceCapabilitiesKHR caps;
    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps) != VK_SUCCESS)
        return fail("vkGetPhysicalDeviceSurfaceCapabilitiesKHR failed");
    if (!found || !(caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT))
    {
        printf("colour-probe: skipped, the surface offers no %s swapchain in %s that takes a copy (%u pairs offered)\n", format->name, space->name, pairCount);
        return PROBE_SKIPPED;
    }

    const float             priority   = 1.0f;
    const VkDeviceQueueCreateInfo queueInfo = {
        .sType            = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = family,
        .queueCount       = 1,
        .pQueuePriorities = &priority,
    };
    const char*              swapchainExtension = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    const VkDeviceCreateInfo deviceInfo         = {
        .sType                   = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount    = 1,
        .pQueueCreateInfos       = &queueInfo,
        .enabledExtensionCount   = 1,
        .ppEnabledExtensionNames = &swapchainExtension,
    };
    VkDevice device = VK_NULL_HANDLE;
    if (vkCreateDevice(physical, &deviceInfo, NULL, &device) != VK_SUCCESS)
        return fail("vkCreateDevice failed");
    VkQueue queue = VK_NULL_HANDLE;
    vkGetDeviceQueue(device, family, 0, &queue);

    uint32_t wanted = caps.minImageCount + 1;
    if (caps.maxImageCount && wanted > caps.maxImageCount)
        wanted = caps.maxImageCount;
    const VkSwapchainCreateInfoKHR swapchainInfo = {
        .sType            = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface          = surface,
        .minImageCount    = wanted,
        .imageFormat      = format->format,
        .imageColorSpace  = space->space,
        .imageExtent      = {WIDTH, HEIGHT},
        .imageArrayLayers = 1,
        .imageUsage       = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform     = caps.currentTransform,
        .compositeAlpha   = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode      = VK_PRESENT_MODE_FIFO_KHR,
        .clipped          = VK_TRUE,
    };
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    if (vkCreateSwapchainKHR(device, &swapchainInfo, NULL, &swapchain) != VK_SUCCESS)
        return fail("vkCreateSwapchainKHR failed");
    uint32_t imageCount = 16;
    VkImage  images[16];
    if (vkGetSwapchainImagesKHR(device, swapchain, &imageCount, images) < VK_SUCCESS || imageCount == 0)
        return fail("vkGetSwapchainImagesKHR failed");

    const uint32_t           bytes      = format->format == VK_FORMAT_R16G16B16A16_SFLOAT ? 8 : 4;
    const VkDeviceSize       size       = (VkDeviceSize) WIDTH * HEIGHT * bytes;
    const VkBufferCreateInfo bufferInfo = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size, .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
    VkBuffer                 buffer     = VK_NULL_HANDLE;
    if (vkCreateBuffer(device, &bufferInfo, NULL, &buffer) != VK_SUCCESS)
        return fail("vkCreateBuffer failed");
    VkMemoryRequirements             needs;
    VkPhysicalDeviceMemoryProperties memories;
    uint32_t                         type = UINT32_MAX;
    vkGetBufferMemoryRequirements(device, buffer, &needs);
    vkGetPhysicalDeviceMemoryProperties(physical, &memories);
    const VkMemoryPropertyFlags hostFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    for (uint32_t i = 0; i < memories.memoryTypeCount && type == UINT32_MAX; i++)
        if ((needs.memoryTypeBits & (1u << i)) && (memories.memoryTypes[i].propertyFlags & hostFlags) == hostFlags)
            type = i;
    const VkMemoryAllocateInfo allocation = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = needs.size, .memoryTypeIndex = type};
    VkDeviceMemory             memory     = VK_NULL_HANDLE;
    void*                      mapped     = NULL;
    if (type == UINT32_MAX || vkAllocateMemory(device, &allocation, NULL, &memory) != VK_SUCCESS || vkBindBufferMemory(device, buffer, memory, 0) != VK_SUCCESS
        || vkMapMemory(device, memory, 0, VK_WHOLE_SIZE, 0, &mapped) != VK_SUCCESS)
        return fail("the frame's buffer got no host-visible memory");
    memset(mapped, 0, (size_t) size);
    const float black[3] = {0.0f, 0.0f, 0.0f};
    for (size_t i = 0; i < (size_t) WIDTH * HEIGHT; i++)
        encode(format->format, black, (unsigned char*) mapped + i * bytes);
    if (pattern)
        drawPattern(mapped, bytes, format, space);
    fflush(stdout);
    vkUnmapMemory(device, memory);

    const VkCommandPoolCreateInfo poolInfo = {
        .sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags            = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = family,
    };
    VkCommandPool pool = VK_NULL_HANDLE;
    if (vkCreateCommandPool(device, &poolInfo, NULL, &pool) != VK_SUCCESS)
        return fail("vkCreateCommandPool failed");
    const VkCommandBufferAllocateInfo commandInfo = {
        .sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool        = pool,
        .level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };
    VkCommandBuffer command = VK_NULL_HANDLE;
    if (vkAllocateCommandBuffers(device, &commandInfo, &command) != VK_SUCCESS)
        return fail("vkAllocateCommandBuffers failed");
    const VkSemaphoreCreateInfo semaphoreInfo = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    const VkFenceCreateInfo     fenceInfo     = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkSemaphore                 acquired = VK_NULL_HANDLE, drawn = VK_NULL_HANDLE;
    VkFence                     done = VK_NULL_HANDLE;
    if (vkCreateSemaphore(device, &semaphoreInfo, NULL, &acquired) != VK_SUCCESS || vkCreateSemaphore(device, &semaphoreInfo, NULL, &drawn) != VK_SUCCESS
        || vkCreateFence(device, &fenceInfo, NULL, &done) != VK_SUCCESS)
        return fail("the frame's semaphores or fence could not be made");

    int presented = 0;
    for (; presented < frames; presented++)
    {
        uint32_t index = 0;
        VkResult result = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, acquired, VK_NULL_HANDLE, &index);
        if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
            return fail("vkAcquireNextImageKHR failed");
        const VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
        vkBeginCommandBuffer(command, &begin);
        VkImageMemoryBarrier change = {
            .sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            .dstAccessMask       = VK_ACCESS_TRANSFER_WRITE_BIT,
            .oldLayout           = VK_IMAGE_LAYOUT_UNDEFINED,
            .newLayout           = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image               = images[index],
            .subresourceRange    = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
        };
        vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &change);
        const VkBufferImageCopy region = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {WIDTH, HEIGHT, 1}};
        vkCmdCopyBufferToImage(command, buffer, images[index], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        change.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        change.dstAccessMask = 0;
        change.oldLayout     = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        change.newLayout     = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, NULL, 0, NULL, 1, &change);
        vkEndCommandBuffer(command);

        const VkPipelineStageFlags stage  = VK_PIPELINE_STAGE_TRANSFER_BIT;
        const VkSubmitInfo         submit = {
            .sType                = VK_STRUCTURE_TYPE_SUBMIT_INFO,
            .waitSemaphoreCount   = 1,
            .pWaitSemaphores      = &acquired,
            .pWaitDstStageMask    = &stage,
            .commandBufferCount   = 1,
            .pCommandBuffers      = &command,
            .signalSemaphoreCount = 1,
            .pSignalSemaphores    = &drawn,
        };
        if (vkQueueSubmit(queue, 1, &submit, done) != VK_SUCCESS)
            return fail("vkQueueSubmit failed");
        const VkPresentInfoKHR present = {
            .sType              = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
            .waitSemaphoreCount = 1,
            .pWaitSemaphores    = &drawn,
            .swapchainCount     = 1,
            .pSwapchains        = &swapchain,
            .pImageIndices      = &index,
        };
        result = vkQueuePresentKHR(queue, &present);
        if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
            return fail("vkQueuePresentKHR failed");
        if (vkWaitForFences(device, 1, &done, VK_TRUE, UINT64_MAX) != VK_SUCCESS || vkResetFences(device, 1, &done) != VK_SUCCESS)
            return fail("the frame's fence was lost");
        if (wl_display_dispatch_pending(display) < 0 || wl_display_flush(display) < 0)
            return fail("the Wayland connection broke while presenting");
    }

    vkDeviceWaitIdle(device);
    vkDestroyFence(device, done, NULL);
    vkDestroySemaphore(device, drawn, NULL);
    vkDestroySemaphore(device, acquired, NULL);
    vkDestroyCommandPool(device, pool, NULL);
    vkDestroyBuffer(device, buffer, NULL);
    vkFreeMemory(device, memory, NULL);
    vkDestroySwapchainKHR(device, swapchain, NULL);
    vkDestroyDevice(device, NULL);
    if (x11Surface != VK_NULL_HANDLE)
        vkDestroySurfaceKHR(instance, x11Surface, NULL);
    vkDestroySurfaceKHR(instance, surface, NULL);
    vkDestroyInstance(instance, NULL);
    if (x11)
        xcb_disconnect(x11);
    xdg_toplevel_destroy(toplevel);
    xdg_surface_destroy(shellSurface);
    wl_surface_destroy(window);
    wl_display_disconnect(display);
    printf("colour-probe: %d presents of a %s swapchain in %s\n", presented, format->name, space->name);
    return 0;
}
