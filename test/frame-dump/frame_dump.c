#include <vulkan/vulkan.h>
#include <vulkan/vk_layer.h>

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static PFN_vkGetInstanceProcAddr g_next_gipa = NULL;
static PFN_vkGetDeviceProcAddr   g_next_gdpa = NULL;
static VkInstance                g_instance  = VK_NULL_HANDLE;
static VkPhysicalDevice          g_physical  = VK_NULL_HANDLE;
static VkDevice                  g_device    = VK_NULL_HANDLE;
static uint32_t                  g_family    = 0;

static PFN_vkGetPhysicalDeviceMemoryProperties g_MemoryProperties = NULL;

static PFN_vkCreateSwapchainKHR     g_CreateSwapchain     = NULL;
static PFN_vkGetSwapchainImagesKHR  g_GetSwapchainImages  = NULL;
static PFN_vkQueuePresentKHR        g_QueuePresent        = NULL;
static PFN_vkQueueSubmit            g_QueueSubmit         = NULL;
static PFN_vkCreateFence            g_CreateFence         = NULL;
static PFN_vkWaitForFences          g_WaitForFences       = NULL;
static PFN_vkDestroyFence           g_DestroyFence        = NULL;
static PFN_vkCreateCommandPool      g_CreateCommandPool   = NULL;
static PFN_vkDestroyCommandPool     g_DestroyCommandPool  = NULL;
static PFN_vkAllocateCommandBuffers g_AllocCommandBuffers = NULL;
static PFN_vkBeginCommandBuffer     g_BeginCommandBuffer  = NULL;
static PFN_vkEndCommandBuffer       g_EndCommandBuffer    = NULL;
static PFN_vkCmdPipelineBarrier     g_CmdPipelineBarrier  = NULL;
static PFN_vkCmdCopyImageToBuffer   g_CmdCopyImageToBuffer = NULL;
static PFN_vkCreateBuffer           g_CreateBuffer        = NULL;
static PFN_vkDestroyBuffer          g_DestroyBuffer       = NULL;
static PFN_vkGetBufferMemoryRequirements g_BufferRequirements = NULL;
static PFN_vkAllocateMemory         g_AllocateMemory      = NULL;
static PFN_vkFreeMemory             g_FreeMemory          = NULL;
static PFN_vkBindBufferMemory       g_BindBufferMemory    = NULL;
static PFN_vkMapMemory              g_MapMemory           = NULL;
static PFN_vkUnmapMemory            g_UnmapMemory         = NULL;

static VkSwapchainKHR  g_swapchain  = VK_NULL_HANDLE;
static VkFormat        g_format     = VK_FORMAT_UNDEFINED;
static VkColorSpaceKHR g_colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
static VkExtent2D      g_extent;
static unsigned        g_presents = 0;

static uint32_t texelBytes(VkFormat format)
{
    switch (format)
    {
        case VK_FORMAT_B8G8R8A8_UNORM:
        case VK_FORMAT_B8G8R8A8_SRGB:
        case VK_FORMAT_R8G8B8A8_UNORM:
        case VK_FORMAT_R8G8B8A8_SRGB:
        case VK_FORMAT_A2R10G10B10_UNORM_PACK32:
        case VK_FORMAT_A2B10G10R10_UNORM_PACK32: return 4;
        case VK_FORMAT_R16G16B16A16_SFLOAT:
        case VK_FORMAT_R16G16B16A16_UNORM: return 8;
        default: return 0;
    }
}

static float halfToFloat(uint16_t half)
{
    const int   exponent = (half >> 10) & 0x1F;
    const int   mantissa = half & 0x3FF;
    const float sign     = (half & 0x8000) ? -1.0f : 1.0f;
    if (exponent == 0)
        return sign * ldexpf((float) mantissa, -24);
    if (exponent == 31)
        return mantissa ? NAN : sign * INFINITY;
    return sign * ldexpf((float) (mantissa | 0x400), exponent - 25);
}

static void decodeTexel(VkFormat format, const unsigned char* texel, float rgb[3])
{
    uint32_t packed;
    uint16_t wide[3];
    switch (format)
    {
        case VK_FORMAT_B8G8R8A8_UNORM:
        case VK_FORMAT_B8G8R8A8_SRGB:
            rgb[0] = (float) texel[2] / 255.0f;
            rgb[1] = (float) texel[1] / 255.0f;
            rgb[2] = (float) texel[0] / 255.0f;
            return;
        case VK_FORMAT_R8G8B8A8_UNORM:
        case VK_FORMAT_R8G8B8A8_SRGB:
            rgb[0] = (float) texel[0] / 255.0f;
            rgb[1] = (float) texel[1] / 255.0f;
            rgb[2] = (float) texel[2] / 255.0f;
            return;
        case VK_FORMAT_A2R10G10B10_UNORM_PACK32:
            memcpy(&packed, texel, 4);
            rgb[0] = (float) ((packed >> 20) & 0x3FF) / 1023.0f;
            rgb[1] = (float) ((packed >> 10) & 0x3FF) / 1023.0f;
            rgb[2] = (float) (packed & 0x3FF) / 1023.0f;
            return;
        case VK_FORMAT_A2B10G10R10_UNORM_PACK32:
            memcpy(&packed, texel, 4);
            rgb[0] = (float) (packed & 0x3FF) / 1023.0f;
            rgb[1] = (float) ((packed >> 10) & 0x3FF) / 1023.0f;
            rgb[2] = (float) ((packed >> 20) & 0x3FF) / 1023.0f;
            return;
        case VK_FORMAT_R16G16B16A16_SFLOAT:
            memcpy(wide, texel, 6);
            for (int c = 0; c < 3; c++)
                rgb[c] = halfToFloat(wide[c]);
            return;
        default:
            memcpy(wide, texel, 6);
            for (int c = 0; c < 3; c++)
                rgb[c] = (float) wide[c] / 65535.0f;
            return;
    }
}

static int writeFrame(const char* path, const unsigned char* texels)
{
    const uint32_t bytes  = texelBytes(g_format);
    const size_t   pixels = (size_t) g_extent.width * g_extent.height;
    float*         values = malloc(pixels * 3 * sizeof(float));
    if (!values)
        return 0;
    for (size_t i = 0; i < pixels; i++)
        decodeTexel(g_format, texels + i * bytes, values + i * 3);
    FILE* file = fopen(path, "wb");
    int   ok   = file != NULL;
    if (ok)
    {
        ok = fprintf(file, "frame-dump %u %u %d %d\n", g_extent.width, g_extent.height, (int) g_format, (int) g_colorSpace) > 0
             && fwrite(values, sizeof(float) * 3, pixels, file) == pixels;
        ok = fclose(file) == 0 && ok;
    }
    free(values);
    return ok;
}

static VkImageMemoryBarrier layoutChange(VkImage image, VkAccessFlags from, VkAccessFlags to, VkImageLayout old, VkImageLayout new)
{
    const VkImageMemoryBarrier change = {
        .sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask       = from,
        .dstAccessMask       = to,
        .oldLayout           = old,
        .newLayout           = new,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image               = image,
        .subresourceRange    = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
    };
    return change;
}

static const char* readPresentedImage(VkQueue queue, const VkPresentInfoKHR* info, const char* path, int* waited)
{
    const VkDeviceSize size = (VkDeviceSize) g_extent.width * g_extent.height * texelBytes(g_format);
    if (size == 0)
        return "the swapchain's format is not one it decodes";
    if (info->waitSemaphoreCount > 8)
        return "the present waits on more than 8 semaphores";

    uint32_t count = 0;
    VkImage  images[32];
    if (g_GetSwapchainImages(g_device, g_swapchain, &count, NULL) != VK_SUCCESS || count == 0 || count > 32)
        return "the swapchain's images could not be listed";
    if (g_GetSwapchainImages(g_device, g_swapchain, &count, images) != VK_SUCCESS || info->pImageIndices[0] >= count)
        return "the swapchain's images could not be listed";
    const VkImage image = images[info->pImageIndices[0]];

    const char*     problem = NULL;
    VkBuffer        buffer  = VK_NULL_HANDLE;
    VkDeviceMemory  memory  = VK_NULL_HANDLE;
    VkCommandPool   pool    = VK_NULL_HANDLE;
    VkFence         fence   = VK_NULL_HANDLE;
    VkCommandBuffer command = VK_NULL_HANDLE;

    const VkBufferCreateInfo bufferInfo = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size  = size,
        .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
    };
    VkMemoryRequirements             needs;
    VkPhysicalDeviceMemoryProperties memories;
    uint32_t                         type = UINT32_MAX;
    if (g_CreateBuffer(g_device, &bufferInfo, NULL, &buffer) != VK_SUCCESS)
        problem = "its buffer could not be made";
    if (!problem)
    {
        g_BufferRequirements(g_device, buffer, &needs);
        g_MemoryProperties(g_physical, &memories);
        const VkMemoryPropertyFlags wanted = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        for (uint32_t i = 0; i < memories.memoryTypeCount && type == UINT32_MAX; i++)
            if ((needs.memoryTypeBits & (1u << i)) && (memories.memoryTypes[i].propertyFlags & wanted) == wanted)
                type = i;
        const VkMemoryAllocateInfo allocation = {
            .sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
            .allocationSize  = needs.size,
            .memoryTypeIndex = type,
        };
        if (type == UINT32_MAX || g_AllocateMemory(g_device, &allocation, NULL, &memory) != VK_SUCCESS
            || g_BindBufferMemory(g_device, buffer, memory, 0) != VK_SUCCESS)
            problem = "its buffer got no host-visible memory";
    }
    const VkCommandPoolCreateInfo poolInfo  = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .queueFamilyIndex = g_family};
    const VkFenceCreateInfo       fenceInfo = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    if (!problem && (g_CreateCommandPool(g_device, &poolInfo, NULL, &pool) != VK_SUCCESS || g_CreateFence(g_device, &fenceInfo, NULL, &fence) != VK_SUCCESS))
        problem = "its command pool or fence could not be made";
    if (!problem)
    {
        const VkCommandBufferAllocateInfo allocate = {
            .sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            .commandPool        = pool,
            .level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
            .commandBufferCount = 1,
        };
        if (g_AllocCommandBuffers(g_device, &allocate, &command) != VK_SUCCESS)
            problem = "its command buffer could not be made";
    }
    if (!problem)
    {
        *(void**) command = *(void**) g_device;
        const VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                                                .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
        g_BeginCommandBuffer(command, &begin);
        const VkImageMemoryBarrier toRead =
            layoutChange(image, 0, VK_ACCESS_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        g_CmdPipelineBarrier(command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &toRead);
        const VkBufferImageCopy region = {
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
            .imageExtent      = {g_extent.width, g_extent.height, 1},
        };
        g_CmdCopyImageToBuffer(command, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer, 1, &region);
        const VkImageMemoryBarrier toPresent =
            layoutChange(image, VK_ACCESS_TRANSFER_READ_BIT, 0, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
        g_CmdPipelineBarrier(command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, NULL, 0, NULL, 1, &toPresent);
        g_EndCommandBuffer(command);

        VkPipelineStageFlags stages[8];
        for (uint32_t i = 0; i < info->waitSemaphoreCount; i++)
            stages[i] = VK_PIPELINE_STAGE_TRANSFER_BIT;
        const VkSubmitInfo submit = {
            .sType              = VK_STRUCTURE_TYPE_SUBMIT_INFO,
            .waitSemaphoreCount = info->waitSemaphoreCount,
            .pWaitSemaphores    = info->pWaitSemaphores,
            .pWaitDstStageMask  = stages,
            .commandBufferCount = 1,
            .pCommandBuffers    = &command,
        };
        if (g_QueueSubmit(queue, 1, &submit, fence) != VK_SUCCESS)
            problem = "its copy could not be submitted";
        else
        {
            void* mapped = NULL;
            *waited      = 1;
            if (g_WaitForFences(g_device, 1, &fence, VK_TRUE, 10000000000ULL) != VK_SUCCESS)
                problem = "its copy did not finish within 10 s";
            else if (g_MapMemory(g_device, memory, 0, VK_WHOLE_SIZE, 0, &mapped) != VK_SUCCESS)
                problem = "its buffer could not be mapped";
            else
            {
                if (!writeFrame(path, mapped))
                    problem = "the file could not be written";
                g_UnmapMemory(g_device, memory);
            }
        }
    }
    if (fence)
        g_DestroyFence(g_device, fence, NULL);
    if (pool)
        g_DestroyCommandPool(g_device, pool, NULL);
    if (buffer)
        g_DestroyBuffer(g_device, buffer, NULL);
    if (memory)
        g_FreeMemory(g_device, memory, NULL);
    return problem;
}

static VKAPI_ATTR VkResult VKAPI_CALL dump_CreateSwapchainKHR(VkDevice device, const VkSwapchainCreateInfoKHR* info, const VkAllocationCallbacks* alloc,
                                                              VkSwapchainKHR* swapchain)
{
    VkSwapchainCreateInfoKHR readable = *info;
    readable.imageUsage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    const VkResult result = g_CreateSwapchain(device, &readable, alloc, swapchain);
    if (result != VK_SUCCESS)
        return result;
    g_swapchain  = *swapchain;
    g_format     = info->imageFormat;
    g_colorSpace = info->imageColorSpace;
    g_extent     = info->imageExtent;
    fprintf(stderr, "frame_dump: swapchain %ux%u in format %d, colour space %d\n", g_extent.width, g_extent.height, (int) g_format, (int) g_colorSpace);
    return result;
}

static VKAPI_ATTR VkResult VKAPI_CALL dump_QueuePresentKHR(VkQueue queue, const VkPresentInfoKHR* info)
{
    const char* frame = getenv("FRAME_DUMP_FRAME");
    const char* path  = getenv("FRAME_DUMP_FILE");
    if (!frame || !path || info->swapchainCount != 1 || info->pSwapchains[0] != g_swapchain)
        return g_QueuePresent(queue, info);
    g_presents++;
    if (g_presents != (unsigned) strtoul(frame, NULL, 10))
        return g_QueuePresent(queue, info);

    int         waited  = 0;
    const char* problem = readPresentedImage(queue, info, path, &waited);
    if (problem)
        fprintf(stderr, "frame_dump: present %u was not read: %s\n", g_presents, problem);
    else
        fprintf(stderr, "frame_dump: present %u written to %s\n", g_presents, path);
    if (!waited)
        return g_QueuePresent(queue, info);
    VkPresentInfoKHR drained = *info;
    drained.waitSemaphoreCount = 0;
    drained.pWaitSemaphores    = NULL;
    return g_QueuePresent(queue, &drained);
}

static VKAPI_ATTR VkResult VKAPI_CALL dump_CreateInstance(const VkInstanceCreateInfo* info, const VkAllocationCallbacks* alloc, VkInstance* instance)
{
    VkLayerInstanceCreateInfo* link = (VkLayerInstanceCreateInfo*) info->pNext;
    while (link && (link->sType != VK_STRUCTURE_TYPE_LOADER_INSTANCE_CREATE_INFO || link->function != VK_LAYER_LINK_INFO))
        link = (VkLayerInstanceCreateInfo*) link->pNext;
    if (!link)
        return VK_ERROR_INITIALIZATION_FAILED;
    g_next_gipa        = link->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    link->u.pLayerInfo = link->u.pLayerInfo->pNext;

    const PFN_vkCreateInstance create = (PFN_vkCreateInstance) g_next_gipa(VK_NULL_HANDLE, "vkCreateInstance");
    const VkResult             result = create(info, alloc, instance);
    if (result != VK_SUCCESS)
        return result;
    g_instance         = *instance;
    g_MemoryProperties = (PFN_vkGetPhysicalDeviceMemoryProperties) g_next_gipa(*instance, "vkGetPhysicalDeviceMemoryProperties");
    return result;
}

static VKAPI_ATTR VkResult VKAPI_CALL dump_CreateDevice(VkPhysicalDevice physical, const VkDeviceCreateInfo* info, const VkAllocationCallbacks* alloc,
                                                        VkDevice* device)
{
    VkLayerDeviceCreateInfo* link = (VkLayerDeviceCreateInfo*) info->pNext;
    while (link && (link->sType != VK_STRUCTURE_TYPE_LOADER_DEVICE_CREATE_INFO || link->function != VK_LAYER_LINK_INFO))
        link = (VkLayerDeviceCreateInfo*) link->pNext;
    if (!link)
        return VK_ERROR_INITIALIZATION_FAILED;
    const PFN_vkGetInstanceProcAddr gipa = link->u.pLayerInfo->pfnNextGetInstanceProcAddr;
    g_next_gdpa                          = link->u.pLayerInfo->pfnNextGetDeviceProcAddr;
    link->u.pLayerInfo                   = link->u.pLayerInfo->pNext;

    const PFN_vkCreateDevice create = (PFN_vkCreateDevice) gipa(g_instance, "vkCreateDevice");
    const VkResult           result = create(physical, info, alloc, device);
    if (result != VK_SUCCESS)
        return result;
    g_device   = *device;
    g_physical = physical;
    g_family   = info->queueCreateInfoCount ? info->pQueueCreateInfos[0].queueFamilyIndex : 0;

    g_CreateSwapchain      = (PFN_vkCreateSwapchainKHR) g_next_gdpa(*device, "vkCreateSwapchainKHR");
    g_GetSwapchainImages   = (PFN_vkGetSwapchainImagesKHR) g_next_gdpa(*device, "vkGetSwapchainImagesKHR");
    g_QueuePresent         = (PFN_vkQueuePresentKHR) g_next_gdpa(*device, "vkQueuePresentKHR");
    g_QueueSubmit          = (PFN_vkQueueSubmit) g_next_gdpa(*device, "vkQueueSubmit");
    g_CreateFence          = (PFN_vkCreateFence) g_next_gdpa(*device, "vkCreateFence");
    g_WaitForFences        = (PFN_vkWaitForFences) g_next_gdpa(*device, "vkWaitForFences");
    g_DestroyFence         = (PFN_vkDestroyFence) g_next_gdpa(*device, "vkDestroyFence");
    g_CreateCommandPool    = (PFN_vkCreateCommandPool) g_next_gdpa(*device, "vkCreateCommandPool");
    g_DestroyCommandPool   = (PFN_vkDestroyCommandPool) g_next_gdpa(*device, "vkDestroyCommandPool");
    g_AllocCommandBuffers  = (PFN_vkAllocateCommandBuffers) g_next_gdpa(*device, "vkAllocateCommandBuffers");
    g_BeginCommandBuffer   = (PFN_vkBeginCommandBuffer) g_next_gdpa(*device, "vkBeginCommandBuffer");
    g_EndCommandBuffer     = (PFN_vkEndCommandBuffer) g_next_gdpa(*device, "vkEndCommandBuffer");
    g_CmdPipelineBarrier   = (PFN_vkCmdPipelineBarrier) g_next_gdpa(*device, "vkCmdPipelineBarrier");
    g_CmdCopyImageToBuffer = (PFN_vkCmdCopyImageToBuffer) g_next_gdpa(*device, "vkCmdCopyImageToBuffer");
    g_CreateBuffer         = (PFN_vkCreateBuffer) g_next_gdpa(*device, "vkCreateBuffer");
    g_DestroyBuffer        = (PFN_vkDestroyBuffer) g_next_gdpa(*device, "vkDestroyBuffer");
    g_BufferRequirements   = (PFN_vkGetBufferMemoryRequirements) g_next_gdpa(*device, "vkGetBufferMemoryRequirements");
    g_AllocateMemory       = (PFN_vkAllocateMemory) g_next_gdpa(*device, "vkAllocateMemory");
    g_FreeMemory           = (PFN_vkFreeMemory) g_next_gdpa(*device, "vkFreeMemory");
    g_BindBufferMemory     = (PFN_vkBindBufferMemory) g_next_gdpa(*device, "vkBindBufferMemory");
    g_MapMemory            = (PFN_vkMapMemory) g_next_gdpa(*device, "vkMapMemory");
    g_UnmapMemory          = (PFN_vkUnmapMemory) g_next_gdpa(*device, "vkUnmapMemory");
    return result;
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL dump_GetDeviceProcAddr(VkDevice device, const char* name);
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL dump_GetInstanceProcAddr(VkInstance instance, const char* name);

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL dump_GetDeviceProcAddr(VkDevice device, const char* name)
{
    if (!strcmp(name, "vkQueuePresentKHR"))
        return (PFN_vkVoidFunction) dump_QueuePresentKHR;
    if (!strcmp(name, "vkCreateSwapchainKHR"))
        return (PFN_vkVoidFunction) dump_CreateSwapchainKHR;
    if (!strcmp(name, "vkGetDeviceProcAddr"))
        return (PFN_vkVoidFunction) dump_GetDeviceProcAddr;
    return g_next_gdpa ? g_next_gdpa(device, name) : NULL;
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL dump_GetInstanceProcAddr(VkInstance instance, const char* name)
{
    if (!instance && strcmp(name, "vkCreateInstance") && strcmp(name, "vkGetInstanceProcAddr") && strncmp(name, "vkEnumerateInstance", 19))
        return NULL;
    if (!strcmp(name, "vkCreateInstance"))
        return (PFN_vkVoidFunction) dump_CreateInstance;
    if (!strcmp(name, "vkCreateDevice"))
        return (PFN_vkVoidFunction) dump_CreateDevice;
    if (!strcmp(name, "vkQueuePresentKHR"))
        return (PFN_vkVoidFunction) dump_QueuePresentKHR;
    if (!strcmp(name, "vkCreateSwapchainKHR"))
        return (PFN_vkVoidFunction) dump_CreateSwapchainKHR;
    if (!strcmp(name, "vkGetInstanceProcAddr"))
        return (PFN_vkVoidFunction) dump_GetInstanceProcAddr;
    if (!strcmp(name, "vkGetDeviceProcAddr"))
        return (PFN_vkVoidFunction) dump_GetDeviceProcAddr;
    return g_next_gipa ? g_next_gipa(instance, name) : NULL;
}

VKAPI_ATTR VkResult VKAPI_CALL vkNegotiateLoaderLayerInterfaceVersion(VkNegotiateLayerInterface* version)
{
    if (!version || version->sType != LAYER_NEGOTIATE_INTERFACE_STRUCT || version->loaderLayerInterfaceVersion < 2)
        return VK_ERROR_INITIALIZATION_FAILED;
    version->loaderLayerInterfaceVersion  = 2;
    version->pfnGetInstanceProcAddr       = dump_GetInstanceProcAddr;
    version->pfnGetDeviceProcAddr         = dump_GetDeviceProcAddr;
    version->pfnGetPhysicalDeviceProcAddr = NULL;
    return VK_SUCCESS;
}
