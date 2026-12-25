#ifndef LAUNCHED_GAME_HPP_INCLUDED
#define LAUNCHED_GAME_HPP_INCLUDED

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>

namespace vkBasalt
{
    inline constexpr std::string_view steamName  = "steam";
    inline constexpr std::string_view lutrisName = "lutris";
    inline constexpr std::string_view heroicName = "heroic";
    inline constexpr std::string_view faugusName = "faugus";

    inline std::string gameKey(std::string_view launcher, std::string_view id)
    {
        constexpr std::string_view blank = " \t";
        const size_t               from  = id.find_first_not_of(blank);
        if (from == std::string_view::npos
            || std::any_of(id.begin(), id.end(), [](char c) { return c != '\t' && (static_cast<unsigned char>(c) < 0x20 || c == 0x7f); }))
            return {};
        return std::string(launcher) + ":" + std::string(id.substr(from, id.find_last_not_of(blank) - from + 1));
    }

    inline bool isSteamAppId(std::string_view id)
    {
        constexpr uint32_t firstShortcutId = 0x80000000u;
        uint32_t           number          = 0;
        const auto [end, error]            = std::from_chars(id.data(), id.data() + id.size(), number);
        return error == std::errc() && end == id.data() + id.size() && id.front() != '0' && number < firstShortcutId;
    }

    template <typename Environment>
    std::string launchedGameKey(const Environment& valueOf)
    {
        const auto value = [&](const char* name) {
            const char* set = valueOf(name);
            return std::string_view(set ? set : "");
        };
        const bool umuSetTheSteamAppId = !value("UMU_ID").empty();
        if (!umuSetTheSteamAppId && isSteamAppId(value("SteamAppId")))
            return gameKey(steamName, value("SteamAppId"));
        if (!value("HEROIC_APP_NAME").empty())
            return gameKey(heroicName, value("HEROIC_APP_NAME"));
        if (!value("LUTRIS_GAME_UUID").empty())
            return gameKey(lutrisName, value("GAME_NAME"));
        return gameKey(faugusName, value("FAUGUSID"));
    }
}

#endif
