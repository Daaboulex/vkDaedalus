#include "settings_manager.hpp"
#include "logger.hpp"

namespace vkBasalt
{
    SettingsManager settingsManager;

    namespace
    {
        using Settings = VkBasaltSettings;

        template<typename Visit>
        void eachFollowedSetting(Visit&& visit)
        {
            for (const auto field : {&Settings::toggleKey, &Settings::frameGenerationKey, &Settings::reloadKey, &Settings::overlayKey, &Settings::previewKey,
                                     &Settings::hudItems, &Settings::palette, &Settings::accent, &Settings::logLevel})
                visit(field);
            for (const auto field : {&Settings::overlayOpacityPercent, &Settings::overlaySizePercent, &Settings::overlaySdrWhiteNits, &Settings::autoApplyDelayMs})
                visit(field);
            for (const auto field : {&Settings::autoApply, &Settings::hud})
                visit(field);
            visit(&Settings::launchNotice);
        }

        template<typename Visit>
        void eachSettingReadAtStart(Visit&& visit)
        {
            for (const auto field : {&Settings::enableOnLaunch, &Settings::depthCapture, &Settings::effectGpuTiming, &Settings::liveReshadeUniforms})
                visit(field);
            visit(&Settings::maxEffects);
        }

        std::optional<std::filesystem::file_time_type> settingsWritten()
        {
            std::error_code unreadable;
            const auto      written = std::filesystem::last_write_time(ConfigSerializer::getBaseConfigDir() + "/settings.conf", unreadable);
            return unreadable ? std::nullopt : std::optional(written);
        }
    }

    void SettingsManager::initialize()
    {
        if (initialized)
            return;

        fileTime   = settingsWritten();
        settings   = ConfigSerializer::loadSettings();
        lastShared = settings;
        Logger::useSettingsLevel(settings.logLevel);
        initialized = true;
    }

    bool SettingsManager::save()
    {
        Settings   onDisk   = ConfigSerializer::loadSettings();
        const auto keepOurs = [&](auto field) {
            if (settings.*field != lastShared.*field)
                onDisk.*field = settings.*field;
        };
        eachFollowedSetting(keepOurs);
        eachSettingReadAtStart(keepOurs);
        const bool success = ConfigSerializer::saveSettings(onDisk);
        if (success)
        {
            Logger::debug("Settings saved to config");
            fileTime   = settingsWritten();
            lastShared = settings;
            takeOver(onDisk);
        }
        else
            Logger::err("Failed to save settings");
        return success;
    }

    bool SettingsManager::takeOutsideChange()
    {
        const auto written = settingsWritten();
        if (written == fileTime)
            return false;
        fileTime = written;
        takeOver(ConfigSerializer::loadSettings());
        return true;
    }

    void SettingsManager::takeOver(const VkBasaltSettings& onDisk)
    {
        eachFollowedSetting([&](auto field) {
            if (settings.*field == lastShared.*field)
                settings.*field = onDisk.*field;
            lastShared.*field = onDisk.*field;
        });
        Logger::useSettingsLevel(settings.logLevel);
    }

}
