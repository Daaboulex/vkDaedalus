#include "drm_usage.hpp"

#include <cmath>
#include <cstdio>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace vkBasalt;

static int failures = 0;

static void expect(bool condition, const std::string& what)
{
    if (condition)
        return;
    std::printf("FAIL: %s\n", what.c_str());
    failures++;
}

static DrmUsage usage(int milliseconds, const std::vector<std::string>& files)
{
    DrmUsage out;
    out.at = std::chrono::steady_clock::time_point(std::chrono::milliseconds(milliseconds));
    for (const std::string& file : files)
    {
        std::istringstream text(file);
        if (const auto client = readDrmClient(text))
            out.clients.insert(*client);
    }
    return out;
}

static bool near(std::optional<float> share, float percent)
{
    return share && std::fabs(*share - percent) < 0.01f;
}

static std::string timed(int client, long long render, long long copy)
{
    return "pos:\t0\nflags:\t02100002\ndrm-driver:\ti915\ndrm-pdev:\t0000:00:02.0\ndrm-client-id:\t" + std::to_string(client) + "\ndrm-engine-render:\t" + std::to_string(render)
           + " ns\ndrm-engine-copy:\t" + std::to_string(copy) + " ns\ndrm-engine-video:\t0 ns\ndrm-engine-capacity-video:\t2\n";
}

static std::string cycled(long long render, long long video, long long total)
{
    const std::string all = std::to_string(total);
    return "drm-driver:\txe\ndrm-client-id:\t7\ndrm-cycles-rcs:\t" + std::to_string(render) + "\ndrm-total-cycles-rcs:\t" + all + "\ndrm-cycles-vcs:\t" + std::to_string(video)
           + "\ndrm-total-cycles-vcs:\t" + all + "\ndrm-engine-capacity-vcs:\t2\n";
}

int main()
{
    expect(near(drmBusyPercent(usage(0, {timed(1, 5'000'000, 0)}), usage(1000, {timed(1, 755'000'000, 100'000'000)})), 75.0f),
           "the busiest engine's time over the time between two readings is the share");
    expect(near(drmBusyPercent(usage(0, {timed(1, 0, 0), timed(2, 0, 0)}), usage(1000, {timed(1, 200'000'000, 0), timed(2, 300'000'000, 0)})), 50.0f),
           "two connections of one program to the GPU add up");
    expect(near(drmBusyPercent(usage(0, {timed(1, 0, 0)}), usage(1000, {timed(1, 200'000'000, 0), timed(1, 200'000'000, 0)})), 20.0f),
           "one connection seen through two file descriptors counts once");
    expect(near(drmBusyPercent(usage(0, {cycled(1000, 0, 10'000)}), usage(1000, {cycled(5000, 0, 20'000)})), 40.0f),
           "a driver that counts cycles gives busy cycles over all cycles");
    expect(near(drmBusyPercent(usage(0, {cycled(0, 0, 10'000)}), usage(1000, {cycled(0, 16'000, 20'000)})), 80.0f),
           "an engine that stands for two is full only when both are");
    expect(near(drmBusyPercent(usage(0, {timed(1, 900, 0)}), usage(1000, {timed(1, 100, 0)})), 0.0f), "a count that went back reads as idle, not as a huge share");
    expect(near(drmBusyPercent(usage(0, {timed(1, 0, 0)}), usage(1000, {timed(1, 3'000'000'000, 0)})), 100.0f), "the share never passes 100");
    expect(!drmBusyPercent(usage(0, {}), usage(1000, {timed(1, 1, 0)})) && !drmBusyPercent(usage(0, {timed(1, 0, 0)}), usage(0, {timed(1, 1, 0)}))
               && !drmBusyPercent(usage(0, {timed(1, 0, 0)}), usage(1000, {timed(2, 1, 0)})),
           "one reading alone, no time between two, or no connection in both gives no share");
    std::istringstream plainFile("pos:\t0\nflags:\t02\nmnt_id:\t14\n");
    std::istringstream silentDriver("drm-driver:\tnouveau\ndrm-client-id:\t3\n");
    expect(!readDrmClient(plainFile) && !readDrmClient(silentDriver), "a plain file, and a driver that reports no engines, are no reading");
    return failures ? 1 : 0;
}
