#include <stdio.h>
#include <stdlib.h>
#include <vulkan/vulkan.h>

#define CHECK(call, what)                                                         \
    do                                                                            \
    {                                                                             \
        VkResult r = (call);                                                      \
        if (r != VK_SUCCESS)                                                      \
        {                                                                         \
            fprintf(stderr, "headless-probe: %s failed with %d\n", what, (int) r); \
            return 1;                                                             \
        }                                                                         \
    } while (0)

int main(int argc, char** argv)
{
    const uint32_t frames = argc > 1 ? (uint32_t) atoi(argv[1]) : 60;

    const char*          instanceExtensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME};
    VkApplicationInfo    app                  = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "headless-probe", .apiVersion = VK_API_VERSION_1_1};
    VkInstanceCreateInfo instanceInfo         = {.sType                   = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                                                 .pApplicationInfo        = &app,
                                                 .enabledExtensionCount   = 2,
                                                 .ppEnabledExtensionNames = instanceExtensions};
    VkInstance           instance;
    CHECK(vkCreateInstance(&instanceInfo, NULL, &instance), "vkCreateInstance");

    uint32_t         gpuCount = 1;
    VkPhysicalDevice gpu;
    VkResult         listed = vkEnumeratePhysicalDevices(instance, &gpuCount, &gpu);
    if ((listed != VK_SUCCESS && listed != VK_INCOMPLETE) || gpuCount == 0)
    {
        fprintf(stderr, "headless-probe: no GPU\n");
        return 1;
    }
    VkPhysicalDeviceIDProperties id         = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES};
    VkPhysicalDeviceProperties2  properties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &id};
    vkGetPhysicalDeviceProperties2(gpu, &properties);
    printf("headless-probe: GPU %s\n", properties.properties.deviceName);
    printf("headless-probe: device ");
    for (size_t i = 0; i < VK_UUID_SIZE; i++)
        printf("%02x", id.deviceUUID[i]);
    printf("\n");

    VkHeadlessSurfaceCreateInfoEXT surfaceInfo = {.sType = VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT};
    VkSurfaceKHR                   surface;
    CHECK(vkCreateHeadlessSurfaceEXT(instance, &surfaceInfo, NULL, &surface), "vkCreateHeadlessSurfaceEXT");

    uint32_t familyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(gpu, &familyCount, NULL);
    VkQueueFamilyProperties families[16];
    if (familyCount > 16)
        familyCount = 16;
    vkGetPhysicalDeviceQueueFamilyProperties(gpu, &familyCount, families);
    uint32_t family = UINT32_MAX;
    for (uint32_t i = 0; i < familyCount; i++)
    {
        VkBool32 presents = VK_FALSE;
        vkGetPhysicalDeviceSurfaceSupportKHR(gpu, i, surface, &presents);
        if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && presents)
        {
            family = i;
            break;
        }
    }
    if (family == UINT32_MAX)
    {
        fprintf(stderr, "headless-probe: no queue family draws and presents to a headless surface\n");
        return 1;
    }

    float                   priority         = 1.0f;
    VkDeviceQueueCreateInfo queueInfo        = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = family, .queueCount = 1, .pQueuePriorities = &priority};
    const char*             deviceExtensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
    VkDeviceCreateInfo      deviceInfo       = {.sType                   = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                                                .queueCreateInfoCount    = 1,
                                                .pQueueCreateInfos       = &queueInfo,
                                                .enabledExtensionCount   = 1,
                                                .ppEnabledExtensionNames = deviceExtensions};
    VkDevice                device;
    CHECK(vkCreateDevice(gpu, &deviceInfo, NULL, &device), "vkCreateDevice");
    VkQueue queue;
    vkGetDeviceQueue(device, family, 0, &queue);

    VkSurfaceCapabilitiesKHR caps;
    CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surface, &caps), "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
    uint32_t           formatCount = 1;
    VkSurfaceFormatKHR format;
    VkResult           formats = vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &formatCount, &format);
    if ((formats != VK_SUCCESS && formats != VK_INCOMPLETE) || formatCount == 0)
    {
        fprintf(stderr, "headless-probe: the headless surface lists no format\n");
        return 1;
    }

    VkExtent2D extent = caps.currentExtent.width == UINT32_MAX ? (VkExtent2D) {640, 480} : caps.currentExtent;
    uint32_t   wanted = caps.minImageCount < 2 ? 2 : caps.minImageCount;
    VkSwapchainCreateInfoKHR swapchainInfo = {.sType            = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
                                              .surface          = surface,
                                              .minImageCount    = wanted,
                                              .imageFormat      = format.format,
                                              .imageColorSpace  = format.colorSpace,
                                              .imageExtent      = extent,
                                              .imageArrayLayers = 1,
                                              .imageUsage       = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                                              .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
                                              .preTransform     = caps.currentTransform,
                                              .compositeAlpha   = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
                                              .presentMode      = VK_PRESENT_MODE_FIFO_KHR,
                                              .clipped          = VK_TRUE};
    VkSwapchainKHR           swapchain;
    CHECK(vkCreateSwapchainKHR(device, &swapchainInfo, NULL, &swapchain), "vkCreateSwapchainKHR");
    uint32_t imageCount = 8;
    VkImage  images[8];
    VkResult got = vkGetSwapchainImagesKHR(device, swapchain, &imageCount, images);
    if (got != VK_SUCCESS && got != VK_INCOMPLETE)
    {
        fprintf(stderr, "headless-probe: vkGetSwapchainImagesKHR failed with %d\n", (int) got);
        return 1;
    }

    VkCommandPoolCreateInfo poolInfo = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = family};
    VkCommandPool           pool;
    CHECK(vkCreateCommandPool(device, &poolInfo, NULL, &pool), "vkCreateCommandPool");
    VkCommandBufferAllocateInfo allocate = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
    VkCommandBuffer             commands;
    CHECK(vkAllocateCommandBuffers(device, &allocate, &commands), "vkAllocateCommandBuffers");

    VkSemaphoreCreateInfo semaphoreInfo = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkSemaphore           acquired, drawn;
    CHECK(vkCreateSemaphore(device, &semaphoreInfo, NULL, &acquired), "vkCreateSemaphore");
    CHECK(vkCreateSemaphore(device, &semaphoreInfo, NULL, &drawn), "vkCreateSemaphore");
    VkFenceCreateInfo fenceInfo = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence           fence;
    CHECK(vkCreateFence(device, &fenceInfo, NULL, &fence), "vkCreateFence");

    for (uint32_t frame = 0; frame < frames; frame++)
    {
        uint32_t index = 0;
        VkResult next  = vkAcquireNextImageKHR(device, swapchain, 5000000000ull, acquired, VK_NULL_HANDLE, &index);
        if (next != VK_SUCCESS && next != VK_SUBOPTIMAL_KHR)
        {
            fprintf(stderr, "headless-probe: vkAcquireNextImageKHR failed with %d at frame %u\n", (int) next, frame);
            return 1;
        }
        VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
        CHECK(vkBeginCommandBuffer(commands, &begin), "vkBeginCommandBuffer");
        VkImageSubresourceRange whole   = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1};
        VkImageMemoryBarrier    toClear = {.sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
                                           .dstAccessMask       = VK_ACCESS_TRANSFER_WRITE_BIT,
                                           .oldLayout           = VK_IMAGE_LAYOUT_UNDEFINED,
                                           .newLayout           = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                           .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                                           .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                                           .image               = images[index],
                                           .subresourceRange    = whole};
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &toClear);
        VkClearColorValue colour = {.float32 = {0.2f, 0.2f, 0.2f, 1.0f}};
        vkCmdClearColorImage(commands, images[index], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &colour, 1, &whole);
        VkImageMemoryBarrier toPresent = toClear;
        toPresent.srcAccessMask        = VK_ACCESS_TRANSFER_WRITE_BIT;
        toPresent.dstAccessMask        = 0;
        toPresent.oldLayout            = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        toPresent.newLayout            = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, NULL, 0, NULL, 1, &toPresent);
        CHECK(vkEndCommandBuffer(commands), "vkEndCommandBuffer");

        VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        VkSubmitInfo         submit    = {.sType                = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                                          .waitSemaphoreCount   = 1,
                                          .pWaitSemaphores      = &acquired,
                                          .pWaitDstStageMask    = &waitStage,
                                          .commandBufferCount   = 1,
                                          .pCommandBuffers      = &commands,
                                          .signalSemaphoreCount = 1,
                                          .pSignalSemaphores    = &drawn};
        CHECK(vkQueueSubmit(queue, 1, &submit, fence), "vkQueueSubmit");
        VkResult waited = vkWaitForFences(device, 1, &fence, VK_TRUE, 5000000000ull);
        if (waited != VK_SUCCESS)
        {
            fprintf(stderr, "headless-probe: the frame's fence did not signal within five seconds (%d) at frame %u\n", (int) waited, frame);
            return 1;
        }
        CHECK(vkResetFences(device, 1, &fence), "vkResetFences");

        VkPresentInfoKHR present = {.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, .waitSemaphoreCount = 1, .pWaitSemaphores = &drawn, .swapchainCount = 1, .pSwapchains = &swapchain, .pImageIndices = &index};
        VkResult         shown   = vkQueuePresentKHR(queue, &present);
        if (shown != VK_SUCCESS && shown != VK_SUBOPTIMAL_KHR)
        {
            fprintf(stderr, "headless-probe: vkQueuePresentKHR failed with %d at frame %u\n", (int) shown, frame);
            return 1;
        }
    }
    vkDeviceWaitIdle(device);
    vkDestroyFence(device, fence, NULL);
    vkDestroySemaphore(device, drawn, NULL);
    vkDestroySemaphore(device, acquired, NULL);
    vkDestroyCommandPool(device, pool, NULL);
    vkDestroySwapchainKHR(device, swapchain, NULL);
    vkDestroyDevice(device, NULL);
    vkDestroySurfaceKHR(instance, surface, NULL);
    vkDestroyInstance(instance, NULL);
    printf("headless-probe: presented %u frames\n", frames);
    return 0;
}
