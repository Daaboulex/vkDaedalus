#include "effects/effect_transfer.hpp"
#include "gpu_chain.hpp"
#include "helper_device.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace vkBasalt
{
    class ImGuiOverlay
    {
    };

    HelperDevice::~HelperDevice() {}
}

using namespace vkBasalt;

struct Given
{
    std::string kind;
    VkDevice    device;
};

struct Driver
{
    std::map<uint64_t, Given> alive;
    std::set<int>             descriptors;
    uint64_t                  last   = 0x1000;
    int                       calls  = 0;
    int                       failAt = 0;
    std::string               failed;
    std::string               wrong;
};

static Driver driver;
static void*  dispatchOfTheGame   = nullptr;
static void*  dispatchOfTheHelper = nullptr;
static void*  dispatchOfCommands[8];

static VkResult answer(const std::string& call)
{
    if (++driver.calls != driver.failAt)
        return VK_SUCCESS;
    driver.failed = call;
    return VK_ERROR_OUT_OF_HOST_MEMORY;
}

template<typename Handle>
static VkResult give(const std::string& kind, VkDevice device, Handle* handle)
{
    const VkResult result = answer(kind);
    if (result != VK_SUCCESS)
    {
        std::memset(handle, 0xAB, sizeof(*handle));
        return result;
    }
    driver.last += 0x10;
    *handle                    = (Handle) driver.last;
    driver.alive[driver.last] = {kind, device};
    return VK_SUCCESS;
}

static void take(const std::string& kind, VkDevice device, uint64_t handle)
{
    if (handle == 0)
        return;
    const auto known = driver.alive.find(handle);
    if (known == driver.alive.end() || known->second.kind != kind)
        driver.wrong = "destroyed what the driver never gave (" + kind + ")";
    else if (known->second.device != device)
        driver.wrong = "destroyed on one device what was made on the other (" + kind + ")";
    else
        driver.alive.erase(known);
}

#define MADE_AND_DESTROYED(Object)                                                                                                   \
    static VKAPI_ATTR VkResult VKAPI_CALL create##Object(                                                                            \
        VkDevice device, const Vk##Object##CreateInfo*, const VkAllocationCallbacks*, Vk##Object* handle)                            \
    {                                                                                                                                \
        return give(#Object, device, handle);                                                                                        \
    }                                                                                                                                \
    static VKAPI_ATTR void VKAPI_CALL destroy##Object(VkDevice device, Vk##Object handle, const VkAllocationCallbacks*)              \
    {                                                                                                                                \
        take(#Object, device, (uint64_t) handle);                                                                                    \
    }

MADE_AND_DESTROYED(Buffer)
MADE_AND_DESTROYED(Image)
MADE_AND_DESTROYED(Semaphore)
MADE_AND_DESTROYED(Fence)
MADE_AND_DESTROYED(QueryPool)

static VKAPI_ATTR VkResult VKAPI_CALL allocateMemory(
    VkDevice device, const VkMemoryAllocateInfo* info, const VkAllocationCallbacks*, VkDeviceMemory* memory)
{
    const VkResult result = give("DeviceMemory", device, memory);
    for (auto* next = static_cast<const VkBaseInStructure*>(info->pNext); result == VK_SUCCESS && next; next = next->pNext)
        if (next->sType == VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR)
            close(reinterpret_cast<const VkImportMemoryFdInfoKHR*>(next)->fd);
    return result;
}

static VKAPI_ATTR void VKAPI_CALL freeMemory(VkDevice device, VkDeviceMemory memory, const VkAllocationCallbacks*)
{
    take("DeviceMemory", device, (uint64_t) memory);
}

static VKAPI_ATTR VkResult VKAPI_CALL allocateCommandBuffers(VkDevice device, const VkCommandBufferAllocateInfo* info, VkCommandBuffer* buffers)
{
    const VkResult result = answer("CommandBuffer");
    for (uint32_t i = 0; i < info->commandBufferCount; i++)
    {
        buffers[i] = VK_NULL_HANDLE;
        for (void*& slot : dispatchOfCommands)
        {
            if (result != VK_SUCCESS || driver.alive.contains((uint64_t) (uintptr_t) &slot))
                continue;
            buffers[i]                                     = (VkCommandBuffer) &slot;
            driver.alive[(uint64_t) (uintptr_t) &slot] = {"CommandBuffer", device};
            break;
        }
    }
    return result;
}

static VKAPI_ATTR void VKAPI_CALL freeCommandBuffers(VkDevice device, VkCommandPool, uint32_t count, const VkCommandBuffer* buffers)
{
    for (uint32_t i = 0; i < count; i++)
        take("CommandBuffer", device, (uint64_t) (uintptr_t) buffers[i]);
}

static VKAPI_ATTR VkResult VKAPI_CALL memoryFd(VkDevice, const VkMemoryGetFdInfoKHR*, int* fd)
{
    const VkResult result = answer("the export of a buffer");
    if (result != VK_SUCCESS)
        return result;
    *fd = open("/dev/null", O_RDONLY | O_CLOEXEC);
    driver.descriptors.insert(*fd);
    return VK_SUCCESS;
}

static VKAPI_ATTR VkResult VKAPI_CALL memoryFdProperties(
    VkDevice, VkExternalMemoryHandleTypeFlagBits, int, VkMemoryFdPropertiesKHR* properties)
{
    properties->memoryTypeBits = 3;
    return answer("the look at an exported buffer");
}

static VKAPI_ATTR void VKAPI_CALL bufferNeeds(VkDevice, VkBuffer, VkMemoryRequirements* needs)
{
    *needs = {65536, 16, 3};
}

static VKAPI_ATTR void VKAPI_CALL imageNeeds(VkDevice, VkImage, VkMemoryRequirements* needs)
{
    *needs = {65536, 16, 3};
}

static VKAPI_ATTR VkResult VKAPI_CALL bindBuffer(VkDevice, VkBuffer, VkDeviceMemory, VkDeviceSize)
{
    return answer("the binding of a buffer");
}

static VKAPI_ATTR VkResult VKAPI_CALL bindImage(VkDevice, VkImage, VkDeviceMemory, VkDeviceSize)
{
    return answer("the binding of an image");
}

static VKAPI_ATTR VkResult VKAPI_CALL idle(VkDevice)
{
    return VK_SUCCESS;
}

static VKAPI_ATTR VkResult VKAPI_CALL begin(VkCommandBuffer, const VkCommandBufferBeginInfo*)
{
    return answer("the start of a recording");
}

static VKAPI_ATTR VkResult VKAPI_CALL end(VkCommandBuffer)
{
    return answer("the end of a recording");
}

static VKAPI_ATTR void VKAPI_CALL resetQueries(VkCommandBuffer, VkQueryPool, uint32_t, uint32_t) {}
static VKAPI_ATTR void VKAPI_CALL writeTimestamp(VkCommandBuffer, VkPipelineStageFlagBits, VkQueryPool, uint32_t) {}
static VKAPI_ATTR void VKAPI_CALL barrier(VkCommandBuffer, VkPipelineStageFlags, VkPipelineStageFlags, VkDependencyFlags, uint32_t,
                                          const VkMemoryBarrier*, uint32_t, const VkBufferMemoryBarrier*, uint32_t, const VkImageMemoryBarrier*)
{
}
static VKAPI_ATTR void VKAPI_CALL copyImage(VkCommandBuffer, VkImage, VkImageLayout, VkImage, VkImageLayout, uint32_t, const VkImageCopy*) {}
static VKAPI_ATTR void VKAPI_CALL toBuffer(VkCommandBuffer, VkImage, VkImageLayout, VkBuffer, uint32_t, const VkBufferImageCopy*) {}
static VKAPI_ATTR void VKAPI_CALL toImage(VkCommandBuffer, VkBuffer, VkImage, VkImageLayout, uint32_t, const VkBufferImageCopy*) {}

static VKAPI_ATTR void VKAPI_CALL memoryTypes(VkPhysicalDevice, VkPhysicalDeviceMemoryProperties* properties)
{
    *properties                              = {};
    properties->memoryTypeCount              = 2;
    properties->memoryTypes[0].propertyFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    properties->memoryTypes[1].propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
}

static VKAPI_ATTR void VKAPI_CALL everyFormat(VkPhysicalDevice, VkFormat, VkFormatProperties* properties)
{
    *properties = {~0u, ~0u, ~0u};
}

static VKAPI_ATTR void VKAPI_CALL aName(VkPhysicalDevice, VkPhysicalDeviceProperties* properties)
{
    std::snprintf(properties->deviceName, sizeof(properties->deviceName), "a made-up GPU");
}

static void standIn(LogicalDevice& device, void*& dispatch)
{
    device.device                                  = (VkDevice) &dispatch;
    device.timestampValidBits                      = 64;
    device.timestampPeriodNanoseconds              = 1.0f;
    device.supportsMutableFormat                   = true;
    device.vkd.CreateBuffer                        = createBuffer;
    device.vkd.DestroyBuffer                       = destroyBuffer;
    device.vkd.CreateImage                         = createImage;
    device.vkd.DestroyImage                        = destroyImage;
    device.vkd.CreateSemaphore                     = createSemaphore;
    device.vkd.DestroySemaphore                    = destroySemaphore;
    device.vkd.CreateFence                         = createFence;
    device.vkd.DestroyFence                        = destroyFence;
    device.vkd.CreateQueryPool                     = createQueryPool;
    device.vkd.DestroyQueryPool                    = destroyQueryPool;
    device.vkd.AllocateMemory                      = allocateMemory;
    device.vkd.FreeMemory                          = freeMemory;
    device.vkd.AllocateCommandBuffers              = allocateCommandBuffers;
    device.vkd.FreeCommandBuffers                  = freeCommandBuffers;
    device.vkd.GetMemoryFdKHR                      = memoryFd;
    device.vkd.GetMemoryFdPropertiesKHR            = memoryFdProperties;
    device.vkd.GetBufferMemoryRequirements         = bufferNeeds;
    device.vkd.GetImageMemoryRequirements          = imageNeeds;
    device.vkd.BindBufferMemory                    = bindBuffer;
    device.vkd.BindImageMemory                     = bindImage;
    device.vkd.DeviceWaitIdle                      = idle;
    device.vkd.BeginCommandBuffer                  = begin;
    device.vkd.EndCommandBuffer                    = end;
    device.vkd.CmdResetQueryPool                   = resetQueries;
    device.vkd.CmdWriteTimestamp                   = writeTimestamp;
    device.vkd.CmdPipelineBarrier                  = barrier;
    device.vkd.CmdCopyImage                        = copyImage;
    device.vkd.CmdCopyImageToBuffer                = toBuffer;
    device.vkd.CmdCopyBufferToImage                = toImage;
    device.vki.GetPhysicalDeviceMemoryProperties   = memoryTypes;
    device.vki.GetPhysicalDeviceFormatProperties   = everyFormat;
    device.vki.GetPhysicalDeviceProperties         = aName;
}

static bool stillExported(int fd)
{
    struct stat open{};
    return fstat(fd, &open) == 0 && S_ISCHR(open.st_mode);
}

static std::string builtAndTakenDown(LogicalDevice& game, const std::shared_ptr<HelperDevice>& helper, int failAt, bool& refused)
{
    driver        = {};
    driver.failAt = failAt;

    VkSwapchainCreateInfoKHR swapchain{};
    swapchain.imageFormat      = VK_FORMAT_B8G8R8A8_UNORM;
    swapchain.imageExtent      = {64, 64};
    swapchain.imageArrayLayers = 1;
    const std::vector<VkImage> images = {(VkImage) 0x10, (VkImage) 0x20};

    const auto copies = [&](LogicalDevice* device, uint32_t, size_t, size_t, const std::vector<VkImage>& slots, uint32_t count,
                            const std::vector<VkImage>& target) {
        const std::vector<VkImage> source(slots.begin(), slots.begin() + count);
        return SegmentRows{{std::make_shared<TransferEffect>(device, swapchain.imageExtent, source, target)}, {"a row"}};
    };

    refused = false;
    try
    {
        buildChain(game, {{helper, 2, 0, 1}, {nullptr, 1, 1, 1}}, swapchain, images, copies, true)->destroy(game);
    }
    catch (const ChainRefusal&)
    {
        refused = true;
    }
    if (!driver.wrong.empty())
        return driver.wrong;
    if (!driver.alive.empty())
        return "left something behind (" + driver.alive.begin()->second.kind + ")";
    for (const int fd : driver.descriptors)
        if (stillExported(fd))
            return "left an exported buffer's file descriptor open";
    return "";
}

int main()
{
    LogicalDevice game;
    standIn(game, dispatchOfTheGame);
    const auto helper = std::make_shared<HelperDevice>();
    standIn(helper->device, dispatchOfTheHelper);

    bool              refused  = false;
    const std::string complete = builtAndTakenDown(game, helper, 0, refused);
    const int         calls    = driver.calls;
    if (refused || !complete.empty())
    {
        std::printf("a chain across two GPUs that no call fails %s\n", refused ? "was refused" : complete.c_str());
        return 1;
    }

    int refusals = 0;
    for (int failAt = 1; failAt <= calls; failAt++)
    {
        const std::string problem = builtAndTakenDown(game, helper, failAt, refused);
        if (!problem.empty())
        {
            std::printf("with call %d of %d failing (%s), the chain %s\n", failAt, calls, driver.failed.c_str(), problem.c_str());
            return 1;
        }
        refusals += refused;
    }
    const int timingPools = 2;
    if (refusals != calls - timingPools)
    {
        std::printf("%d of %d failing calls refused the chain, want all but the %d query pools it can do without\n", refusals, calls, timingPools);
        return 1;
    }
    std::printf("a chain across two GPUs: each of its %d calls failed once, nothing unknown destroyed and nothing left behind\n", calls);
    return 0;
}
