#include "gpu_probe.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace vkBasalt;
namespace fs = std::filesystem;

static int failures = 0;

static void expect(bool condition, const std::string& what)
{
    if (condition)
        return;
    std::printf("FAIL: %s\n", what.c_str());
    failures++;
}

static GpuEntry cardWith(const fs::path& card, GpuVendor vendor, const std::vector<std::pair<std::string, std::string>>& files)
{
    fs::create_directories(card / "device");
    for (const auto& [name, value] : files)
        std::ofstream(card / "device" / name) << value << "\n";
    GpuEntry entry;
    entry.vendor      = vendor;
    entry.drmCardPath = card.string();
    return entry;
}

static GpuEntry nvidiaAt(const std::string& pciAddress)
{
    GpuEntry entry;
    entry.vendor     = GpuVendor::NVIDIA;
    entry.pciAddress = pciAddress;
    return entry;
}

static void sample(std::vector<GpuEntry>& gpus)
{
    for (GpuEntry& gpu : gpus)
        sampleGpuStats(gpu);
}

int main(int argc, char** argv)
{
    if (argc != 2)
        return 2;
    const fs::path dir = argv[1];
    fs::remove_all(dir);

    std::vector<GpuEntry> gpus = {
        cardWith(dir / "amd", GpuVendor::AMD,
                 {{"gpu_busy_percent", "42"}, {"mem_info_vram_used", "2147483648"}, {"mem_info_vram_total", "17179869184"},
                  {"mem_info_gtt_used", "1048576"}, {"mem_info_gtt_total", "4194304"}}),
        cardWith(dir / "intel", GpuVendor::Intel, {}),
        cardWith(dir / "silent", GpuVendor::AMD, {}),
        nvidiaAt("0000:41:00.0"),
        nvidiaAt("0000:01:00.0"),
        GpuEntry{},
    };
    attachNvml(gpus);
    sample(gpus);

    expect(gpus[0].busyPercent == 42.0f, "an AMD GPU's usage is the kernel's gpu_busy_percent");
    expect(gpus[0].vramUsedMB == 2048.0f && gpus[0].vramTotalMB == 16384.0f && gpus[0].gttUsedMB == 1.0f && gpus[0].gttTotalMB == 4.0f,
           "an AMD GPU's memory is the kernel's, in megabytes");
    expect(gpus[1].busyPercent < 0.0f && gpus[2].busyPercent < 0.0f && gpus[2].vramTotalMB < 0.0f, "a GPU whose driver reports nothing has no reading, not 0");
    expect(gpus[3].busyPercent == 87.0f && gpus[3].vramUsedMB == 3072.0f && gpus[4].busyPercent == 11.0f && gpus[4].vramUsedMB == 512.0f,
           "each of two NVIDIA cards gets the readings of the card at its own PCI address, whatever order NVML lists them in");
    expect(gpus[5].busyPercent < 0.0f, "a GPU of an unknown vendor has no reading");

    fs::remove(dir / "amd" / "device" / "gpu_busy_percent");
    sample(gpus);
    expect(gpus[0].busyPercent < 0.0f, "a reading that went away is dropped, not kept from the sample before");
    expect(gpus[3].busyPercent == 87.0f, "an NVIDIA card keeps its readings on later samples");

    if (failures == 0)
        std::printf("GPU readings: all cases passed\n");
    return failures == 0 ? 0 : 1;
}
