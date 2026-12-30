#include "instance_gpus.hpp"

#include <algorithm>
#include <cstring>

namespace vkBasalt
{
    std::vector<VkExtensionProperties> deviceExtensions(const InstanceDispatch& vki, VkPhysicalDevice physical)
    {
        uint32_t count = 0;
        if (vki.EnumerateDeviceExtensionProperties(physical, nullptr, &count, nullptr) != VK_SUCCESS)
            return {};
        std::vector<VkExtensionProperties> offered(count);
        if (vki.EnumerateDeviceExtensionProperties(physical, nullptr, &count, offered.data()) < 0)
            return {};
        offered.resize(count);
        return offered;
    }

    bool offersExtension(const std::vector<VkExtensionProperties>& offered, const char* name)
    {
        return std::any_of(offered.begin(), offered.end(), [name](const VkExtensionProperties& p) { return !std::strcmp(p.extensionName, name); });
    }

    namespace
    {
        template<typename Properties>
        std::optional<Properties> extensionProperties(const InstanceDispatch& vki, const InstanceGpu& gpu, const std::vector<VkExtensionProperties>& offered,
                                                      const char* extension, VkStructureType type)
        {
            if (gpu.properties.apiVersion < VK_API_VERSION_1_1 || !vki.GetPhysicalDeviceProperties2 || !offersExtension(offered, extension))
                return std::nullopt;
            Properties properties{};
            properties.sType = type;
            VkPhysicalDeviceProperties2 properties2{};
            properties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
            properties2.pNext = &properties;
            vki.GetPhysicalDeviceProperties2(gpu.physical, &properties2);
            return properties;
        }
    }

    std::vector<InstanceGpu> listInstanceGpus(const InstanceDispatch& vki, VkInstance instance)
    {
        uint32_t count = 0;
        if (!vki.EnumeratePhysicalDevices || vki.EnumeratePhysicalDevices(instance, &count, nullptr) != VK_SUCCESS)
            return {};
        std::vector<VkPhysicalDevice> physicals(count);
        if (vki.EnumeratePhysicalDevices(instance, &count, physicals.data()) < 0)
            return {};
        physicals.resize(count);

        std::vector<InstanceGpu> gpus;
        for (VkPhysicalDevice physical : physicals)
        {
            InstanceGpu gpu;
            gpu.physical = physical;
            vki.GetPhysicalDeviceProperties(physical, &gpu.properties);
            gpu.id = {gpu.properties.vendorID, gpu.properties.deviceID, std::nullopt};
            const std::vector<VkExtensionProperties> offered = deviceExtensions(vki, physical);
            if (const auto pci = extensionProperties<VkPhysicalDevicePCIBusInfoPropertiesEXT>(vki, gpu, offered, VK_EXT_PCI_BUS_INFO_EXTENSION_NAME,
                                                                                              VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PCI_BUS_INFO_PROPERTIES_EXT))
                gpu.id.pci = PciAddress{pci->pciDomain, pci->pciBus, pci->pciDevice, pci->pciFunction};
            if (const auto drm = extensionProperties<VkPhysicalDeviceDrmPropertiesEXT>(vki, gpu, offered, VK_EXT_PHYSICAL_DEVICE_DRM_EXTENSION_NAME,
                                                                                       VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRM_PROPERTIES_EXT))
                if (drm->hasRender)
                    gpu.renderMinor = static_cast<uint32_t>(drm->renderMinor);
            gpus.push_back(gpu);
        }
        return gpus;
    }

    std::vector<NumberedGpu> numberedInstanceGpus(const std::vector<InstanceGpu>& gpus, VkPhysicalDevice game, const std::vector<GpuListEntry>& list)
    {
        std::vector<GpuCandidate> candidates;
        std::vector<bool>         offerable;
        size_t                    gameIndex = gpus.size();
        for (size_t i = 0; i < gpus.size(); i++)
        {
            candidates.push_back(gpus[i].id);
            offerable.push_back(gpus[i].properties.deviceType != VK_PHYSICAL_DEVICE_TYPE_CPU);
            if (gpus[i].physical == game)
                gameIndex = i;
        }
        return numberedGpus(candidates, gameIndex, list, offerable);
    }

    MakoGpus makoGpusOf(const std::vector<InstanceGpu>& gpus, VkPhysicalDevice game, const std::vector<GpuListEntry>& list)
    {
        MakoGpus out;
        for (const NumberedGpu& numbered : numberedInstanceGpus(gpus, game, list))
        {
            const InstanceGpu& gpu = gpus[numbered.index];
            const MakoGpu      named{gpu.properties.deviceName, gpu.id.vendor, gpu.id.device, gpu.id.pci};
            if (numbered.number == gameGpu)
                out.game = named;
            else
                out.others.push_back({numbered.number, named});
        }
        return out;
    }
}
