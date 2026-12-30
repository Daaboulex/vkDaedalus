#include "overlay/gpu_readings.hpp"

#include "background_work.hpp"

namespace vkBasalt
{
    void GpuReadings::refresh(std::chrono::milliseconds interval, bool usersAsked)
    {
        constexpr std::chrono::seconds usersInterval{3};
        if (sample.valid() && sample.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        {
            inventory = sample.get();
            samples++;
        }

        const auto now = std::chrono::steady_clock::now();
        if (sample.valid() || (sampledAt && now - *sampledAt < interval))
            return;
        sampledAt            = now;
        const bool withUsers = usersAsked && (!usersSampledAt || now - *usersSampledAt >= usersInterval);
        if (withUsers)
            usersSampledAt = now;
        sample = std::async(std::launch::async, [gpus = inventory, first = samples == 0, withUsers, &work = BackgroundWork::instance()]() mutable {
            const BackgroundWork::Running running(work);
            if (running.stopped())
                return gpus;
            if (first)
                attachNvml(gpus);
            for (GpuEntry& gpu : gpus)
                sampleGpuStats(gpu);
            if (withUsers)
                sampleDrmUsers(gpus);
            return gpus;
        });
    }
}
