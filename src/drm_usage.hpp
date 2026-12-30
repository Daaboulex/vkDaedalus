#pragma once

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <istream>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace vkBasalt
{
    struct DrmEngineUse
    {
        uint64_t busyNs      = 0;
        uint64_t cycles      = 0;
        uint64_t totalCycles = 0;
        uint64_t capacity    = 1;
    };

    using DrmEngines = std::map<std::string, DrmEngineUse>;

    struct DrmUsage
    {
        std::map<std::string, DrmEngines>     clients;
        std::chrono::steady_clock::time_point at{};
    };

    inline std::optional<std::pair<std::string, DrmEngines>> readDrmClient(std::istream& fdinfo)
    {
        std::string client;
        DrmEngines  engines;
        for (std::string line; std::getline(fdinfo, line);)
        {
            const size_t colon = line.find(':');
            if (line.rfind("drm-", 0) != 0 || colon == std::string::npos)
                continue;
            const std::string_view key   = std::string_view(line).substr(0, colon);
            const size_t           start = line.find_first_not_of(" \t", colon + 1);
            if (start == std::string::npos)
                continue;
            if (key == "drm-client-id")
            {
                client = line.substr(start);
                continue;
            }
            uint64_t value = 0;
            if (std::from_chars(line.data() + start, line.data() + line.size(), value).ec != std::errc())
                continue;
            const auto engine = [&](std::string_view prefix) -> DrmEngineUse* {
                return key.substr(0, prefix.size()) == prefix ? &engines[std::string(key.substr(prefix.size()))] : nullptr;
            };
            if (DrmEngineUse* counted = engine("drm-engine-capacity-"))
                counted->capacity = std::max<uint64_t>(1, value);
            else if (DrmEngineUse* timed = engine("drm-engine-"))
                timed->busyNs = value;
            else if (DrmEngineUse* total = engine("drm-total-cycles-"))
                total->totalCycles = value;
            else if (DrmEngineUse* cycled = engine("drm-cycles-"))
                cycled->cycles = value;
        }
        if (client.empty() || engines.empty())
            return std::nullopt;
        return std::pair(client, engines);
    }

    inline std::optional<float> drmBusyPercent(const DrmUsage& before, const DrmUsage& after)
    {
        const double elapsedNs = std::chrono::duration<double, std::nano>(after.at - before.at).count();
        if (before.clients.empty() || after.clients.empty() || elapsedNs <= 0.0)
            return std::nullopt;
        const auto grown = [](uint64_t from, uint64_t to) { return to > from ? static_cast<double>(to - from) : 0.0; };

        std::map<std::string, double> shares;
        for (const auto& [client, engines] : after.clients)
        {
            const auto earlier = before.clients.find(client);
            if (earlier == before.clients.end())
                continue;
            for (const auto& [name, now] : engines)
            {
                const auto then = earlier->second.find(name);
                if (then == earlier->second.end())
                    continue;
                const double total = grown(then->second.totalCycles, now.totalCycles);
                const double busy  = total > 0.0 ? grown(then->second.cycles, now.cycles) / total : grown(then->second.busyNs, now.busyNs) / elapsedNs;
                shares[name] += busy / static_cast<double>(now.capacity);
            }
        }
        if (shares.empty())
            return std::nullopt;
        const auto busiest = std::max_element(shares.begin(), shares.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
        return static_cast<float>(std::min(1.0, busiest->second) * 100.0);
    }
}
