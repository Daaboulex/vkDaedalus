#ifndef CLEAR_PRESENTER_H_INCLUDED
#define CLEAR_PRESENTER_H_INCLUDED

#include <vulkan/vulkan.h>

#include <stdio.h>
#include <stdlib.h>

enum
{
    PRESENTER_SLOTS = 2
};

struct clear_presenter
{
    const char*      name;
    VkInstance       instance;
    VkSurfaceKHR     surface;
    VkDevice         device;
    VkQueue          queue;
    VkSwapchainKHR   swapchain;
    VkCommandPool    pool;
    uint32_t         imageCount;
    VkImage*         images;
    VkCommandBuffer* commands;
    VkSemaphore*     rendered;
    VkFence*         lastUse;
    VkSemaphore      acquired[PRESENTER_SLOTS];
    VkFence          inFlight[PRESENTER_SLOTS];
};

static int presenterFail(const struct clear_presenter* presenter, const char* why)
{
    fprintf(stderr, "%s: %s\n", presenter->name, why);
    return 1;
}

static int presenterRecordClear(const struct clear_presenter* presenter, VkCommandBuffer cmd, VkImage image)
{
    const VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    if (vkBeginCommandBuffer(cmd, &begin) != VK_SUCCESS)
        return presenterFail(presenter, "vkBeginCommandBuffer failed");
    const VkImageSubresourceRange range   = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkImageMemoryBarrier          barrier = {
        .sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .dstAccessMask       = VK_ACCESS_TRANSFER_WRITE_BIT,
        .oldLayout           = VK_IMAGE_LAYOUT_UNDEFINED,
        .newLayout           = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image               = image,
        .subresourceRange    = range,
    };
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &barrier);
    const VkClearColorValue colour = {.float32 = {0.2f, 0.25f, 0.5f, 1.0f}};
    vkCmdClearColorImage(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &colour, 1, &range);
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = 0;
    barrier.oldLayout     = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.newLayout     = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, NULL, 0, NULL, 1, &barrier);
    return vkEndCommandBuffer(cmd) == VK_SUCCESS ? 0 : presenterFail(presenter, "vkEndCommandBuffer failed");
}

static int presenterInstance(struct clear_presenter* presenter, const char* name, const char* surfaceExtension)
{
    presenter->name                         = name;
    const char* const          extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, surfaceExtension};
    const VkApplicationInfo    app          = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = name, .apiVersion = VK_API_VERSION_1_1};
    const VkInstanceCreateInfo instanceInfo = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app, .enabledExtensionCount = 2, .ppEnabledExtensionNames = extensions};
    if (vkCreateInstance(&instanceInfo, NULL, &presenter->instance) != VK_SUCCESS)
        return presenterFail(presenter, "vkCreateInstance failed");
    return 0;
}

static int presenterStart(struct clear_presenter* presenter, VkExtent2D ownExtent)
{
    uint32_t         count    = 1;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    const VkResult   listed   = vkEnumeratePhysicalDevices(presenter->instance, &count, &physical);
    if ((listed != VK_SUCCESS && listed != VK_INCOMPLETE) || count == 0)
        return presenterFail(presenter, "no physical device");

    uint32_t families = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &families, NULL);
    VkQueueFamilyProperties* properties = calloc(families ? families : 1, sizeof(*properties));
    if (!properties)
        return presenterFail(presenter, "out of memory");
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &families, properties);
    uint32_t family = families;
    for (uint32_t i = 0; i < families && family == families; i++)
    {
        VkBool32 presents = VK_FALSE;
        vkGetPhysicalDeviceSurfaceSupportKHR(physical, i, presenter->surface, &presents);
        if (presents && (properties[i].queueFlags & VK_QUEUE_GRAPHICS_BIT))
            family = i;
    }
    free(properties);
    if (family == families)
        return presenterFail(presenter, "no graphics queue family presents to the window");
    const float                   priority  = 1.0f;
    const VkDeviceQueueCreateInfo queueInfo = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = family, .queueCount = 1, .pQueuePriorities = &priority};
    const char* const        deviceExtensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    const VkDeviceCreateInfo deviceInfo         = {.sType                   = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                                                   .queueCreateInfoCount    = 1,
                                                   .pQueueCreateInfos       = &queueInfo,
                                                   .enabledExtensionCount   = 1,
                                                   .ppEnabledExtensionNames = deviceExtensions};
    if (vkCreateDevice(physical, &deviceInfo, NULL, &presenter->device) != VK_SUCCESS)
        return presenterFail(presenter, "vkCreateDevice failed");
    vkGetDeviceQueue(presenter->device, family, 0, &presenter->queue);

    VkSurfaceCapabilitiesKHR caps;
    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, presenter->surface, &caps) != VK_SUCCESS
        || !(caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT))
        return presenterFail(presenter, "the surface cannot be cleared by a transfer");
    uint32_t formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(physical, presenter->surface, &formatCount, NULL);
    VkSurfaceFormatKHR* formats = calloc(formatCount ? formatCount : 1, sizeof(*formats));
    if (!formats)
        return presenterFail(presenter, "out of memory");
    vkGetPhysicalDeviceSurfaceFormatsKHR(physical, presenter->surface, &formatCount, formats);
    const VkSurfaceFormatKHR chosen = formats[0];
    free(formats);
    uint32_t minImages = caps.minImageCount + 1;
    if (caps.maxImageCount != 0 && minImages > caps.maxImageCount)
        minImages = caps.maxImageCount;
    const VkSwapchainCreateInfoKHR swapchainInfo = {
        .sType            = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface          = presenter->surface,
        .minImageCount    = minImages,
        .imageFormat      = chosen.format,
        .imageColorSpace  = chosen.colorSpace,
        .imageExtent      = caps.currentExtent.width != UINT32_MAX ? caps.currentExtent : ownExtent,
        .imageArrayLayers = 1,
        .imageUsage       = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform     = caps.currentTransform,
        .compositeAlpha   = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode      = VK_PRESENT_MODE_FIFO_KHR,
        .clipped          = VK_TRUE,
    };
    if (vkCreateSwapchainKHR(presenter->device, &swapchainInfo, NULL, &presenter->swapchain) != VK_SUCCESS)
        return presenterFail(presenter, "vkCreateSwapchainKHR failed");
    vkGetSwapchainImagesKHR(presenter->device, presenter->swapchain, &presenter->imageCount, NULL);
    const uint32_t slots = presenter->imageCount ? presenter->imageCount : 1;
    presenter->images    = calloc(slots, sizeof(*presenter->images));
    presenter->commands  = calloc(slots, sizeof(*presenter->commands));
    presenter->rendered  = calloc(slots, sizeof(*presenter->rendered));
    presenter->lastUse   = calloc(slots, sizeof(*presenter->lastUse));
    if (!presenter->images || !presenter->commands || !presenter->rendered || !presenter->lastUse)
        return presenterFail(presenter, "out of memory");
    vkGetSwapchainImagesKHR(presenter->device, presenter->swapchain, &presenter->imageCount, presenter->images);
    const VkCommandPoolCreateInfo poolInfo = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .queueFamilyIndex = family};
    if (vkCreateCommandPool(presenter->device, &poolInfo, NULL, &presenter->pool) != VK_SUCCESS)
        return presenterFail(presenter, "vkCreateCommandPool failed");
    const VkCommandBufferAllocateInfo allocate = {.sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                                                  .commandPool        = presenter->pool,
                                                  .level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                                                  .commandBufferCount = presenter->imageCount};
    if (vkAllocateCommandBuffers(presenter->device, &allocate, presenter->commands) != VK_SUCCESS)
        return presenterFail(presenter, "vkAllocateCommandBuffers failed");
    const VkSemaphoreCreateInfo semaphoreInfo = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    for (uint32_t i = 0; i < presenter->imageCount; i++)
        if (vkCreateSemaphore(presenter->device, &semaphoreInfo, NULL, &presenter->rendered[i]) != VK_SUCCESS
            || presenterRecordClear(presenter, presenter->commands[i], presenter->images[i]) != 0)
            return presenterFail(presenter, "a frame could not be prepared");
    const VkFenceCreateInfo fenceInfo = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, .flags = VK_FENCE_CREATE_SIGNALED_BIT};
    for (int s = 0; s < PRESENTER_SLOTS; s++)
        if (vkCreateSemaphore(presenter->device, &semaphoreInfo, NULL, &presenter->acquired[s]) != VK_SUCCESS
            || vkCreateFence(presenter->device, &fenceInfo, NULL, &presenter->inFlight[s]) != VK_SUCCESS)
            return presenterFail(presenter, "vkCreateSemaphore or vkCreateFence failed");
    return 0;
}

static int presenterFrame(struct clear_presenter* presenter, unsigned long frame)
{
    const uint32_t slot = (uint32_t)(frame % PRESENTER_SLOTS);
    if (vkWaitForFences(presenter->device, 1, &presenter->inFlight[slot], VK_TRUE, UINT64_MAX) != VK_SUCCESS
        || vkResetFences(presenter->device, 1, &presenter->inFlight[slot]) != VK_SUCCESS)
        return presenterFail(presenter, "vkWaitForFences failed");
    uint32_t       index = 0;
    const VkResult got   = vkAcquireNextImageKHR(presenter->device, presenter->swapchain, UINT64_MAX, presenter->acquired[slot], VK_NULL_HANDLE, &index);
    if (got != VK_SUCCESS && got != VK_SUBOPTIMAL_KHR)
        return presenterFail(presenter, "vkAcquireNextImageKHR failed");
    if (presenter->lastUse[index] != VK_NULL_HANDLE && presenter->lastUse[index] != presenter->inFlight[slot]
        && vkWaitForFences(presenter->device, 1, &presenter->lastUse[index], VK_TRUE, UINT64_MAX) != VK_SUCCESS)
        return presenterFail(presenter, "vkWaitForFences on the image's last frame failed");
    presenter->lastUse[index]            = presenter->inFlight[slot];
    const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    const VkSubmitInfo         submit    = {.sType                = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                                            .waitSemaphoreCount   = 1,
                                            .pWaitSemaphores      = &presenter->acquired[slot],
                                            .pWaitDstStageMask    = &waitStage,
                                            .commandBufferCount   = 1,
                                            .pCommandBuffers      = &presenter->commands[index],
                                            .signalSemaphoreCount = 1,
                                            .pSignalSemaphores    = &presenter->rendered[index]};
    if (vkQueueSubmit(presenter->queue, 1, &submit, presenter->inFlight[slot]) != VK_SUCCESS)
        return presenterFail(presenter, "vkQueueSubmit failed");
    const VkPresentInfoKHR present = {.sType              = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
                                      .waitSemaphoreCount = 1,
                                      .pWaitSemaphores    = &presenter->rendered[index],
                                      .swapchainCount     = 1,
                                      .pSwapchains        = &presenter->swapchain,
                                      .pImageIndices      = &index};
    const VkResult         shown   = vkQueuePresentKHR(presenter->queue, &present);
    if (shown != VK_SUCCESS && shown != VK_SUBOPTIMAL_KHR)
        return presenterFail(presenter, "vkQueuePresentKHR failed");
    return 0;
}

static void presenterStop(struct clear_presenter* presenter)
{
    for (int s = 0; s < PRESENTER_SLOTS; s++)
    {
        vkDestroySemaphore(presenter->device, presenter->acquired[s], NULL);
        vkDestroyFence(presenter->device, presenter->inFlight[s], NULL);
    }
    for (uint32_t i = 0; i < presenter->imageCount; i++)
        vkDestroySemaphore(presenter->device, presenter->rendered[i], NULL);
    vkDestroyCommandPool(presenter->device, presenter->pool, NULL);
    vkDestroySwapchainKHR(presenter->device, presenter->swapchain, NULL);
    vkDestroyDevice(presenter->device, NULL);
    vkDestroySurfaceKHR(presenter->instance, presenter->surface, NULL);
    vkDestroyInstance(presenter->instance, NULL);
    free(presenter->images);
    free(presenter->commands);
    free(presenter->rendered);
    free(presenter->lastUse);
}

#endif
