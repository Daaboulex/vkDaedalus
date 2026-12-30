#pragma once

#include <chrono>
#include <cstddef>
#include <future>
#include <optional>
#include <vector>

#include "gpu_probe.hpp"

namespace vkBasalt
{
    class GpuReadings
    {
    public:
        explicit GpuReadings(LogicalDevice* device) : inventory(buildGpuInventory(device)) {}

        void refresh(std::chrono::milliseconds interval, bool usersAsked = false);

        const std::vector<GpuEntry>& gpus() const { return inventory; }
        bool                         settled() const { return samples >= 2; }

    private:
        using TimePoint = std::chrono::steady_clock::time_point;

        std::vector<GpuEntry>              inventory;
        std::future<std::vector<GpuEntry>> sample;
        std::optional<TimePoint>           sampledAt;
        std::optional<TimePoint>           usersSampledAt;
        size_t                             samples = 0;
    };
}
