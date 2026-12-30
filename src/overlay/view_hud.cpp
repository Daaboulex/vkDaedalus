#include "imgui_overlay.hpp"

#include "frame_generation_place.hpp"
#include "latency_stats.hpp"
#include "logger.hpp"
#include "logical_device.hpp"
#include "overlay/frame_layout.hpp"
#include "overlay/gpu_readings.hpp"
#include "overlay/hud.hpp"
#include "overlay/widgets.hpp"

#include "imgui.h"

namespace vkBasalt
{
    bool ImGuiOverlay::hudShowing() const
    {
        return settingsManager.getHud() && hudItemsFrom(settingsManager.getHudItems()).has_value();
    }

    std::vector<HudGpu> ImGuiOverlay::hudGpus()
    {
        constexpr std::chrono::seconds interval{1};
        const GpuReadings&             readings = freshGpuReadings(interval);
        std::vector<HudGpu>            shown;
        if (!readings.settled())
            return shown;
        const auto add = [&](uint32_t number, VkPhysicalDevice physical) {
            const auto entry = std::find_if(readings.gpus().begin(), readings.gpus().end(), [&](const GpuEntry& gpu) { return gpu.physical == physical; });
            const bool reads = entry != readings.gpus().end() && entry->busyPercent >= 0.0f;
            shown.push_back({number, reads ? std::optional<float>(entry->busyPercent) : std::nullopt});
        };
        add(gameGpu, pLogicalDevice->physicalDevice);
        for (const auto& [number, physical] : latency.chainGpus)
            add(number, physical);
        return shown;
    }

    bool ImGuiOverlay::showsRoundTrip() const
    {
        if (visible)
            return showsCard(OverlaySection::Performance) || showsCard(OverlaySection::Gpus);
        if (!hudShowing())
            return false;
        const std::vector<HudItem> items = *hudItemsFrom(settingsManager.getHudItems());
        return std::find(items.begin(), items.end(), HudItem::EffectsTime) != items.end();
    }

    void ImGuiOverlay::renderHud()
    {
        ImGuiIO&          io     = ImGui::GetIO();
        const float       s      = frameScale(io.DisplaySize.x, io.DisplaySize.y, desktopScale().scale);
        applyLook(s);
        ui::beginFrame(fonts);
        const OverlayPalette&         palette    = activePalette();
        const std::vector<HudItem>    items      = *hudItemsFrom(settingsManager.getHudItems());
        const bool                          fps        = std::find(items.begin(), items.end(), HudItem::Fps) != items.end();
        const std::optional<uint32_t>       multiplier = fps ? frameGenerationMultiplierHere() : std::nullopt;
        const std::optional<AdaptiveTarget> adaptive   = fps ? frameGenerationAdaptiveHere() : std::nullopt;
        const bool                          after      = (multiplier || adaptive) && effectsRunAfterFrameGeneration(pLogicalDevice->frameGenerationPlace);
        const EffectsSpanState              onGameGpu  =
            effectsSpanState(latency.effectsOn, latency.effectTimingSetting, latency.effectTimingOn, latency.effectsSpanMilliseconds.has_value());
        const std::optional<double> effects =
            effectsOnEveryGpuMs(onGameGpu, latency.effectsSpanMilliseconds, latency.handsOff, latency.roundTripMilliseconds, latency.rowsAfterReturn);
        const std::vector<HudGpu>      gpus    = std::find(items.begin(), items.end(), HudItem::GpuUsage) != items.end() ? hudGpus() : std::vector<HudGpu>{};
        const FrameStats               counted = latency.shownLastSecondMs ? frameStats(*latency.shownLastSecondMs) : FrameStats{};
        const std::vector<std::string> lines   = hudLines(items, frameStats(latency.lastSecondMs), frameStats(latency.lastTenSecondsMs), multiplier, adaptive, after,
                                                          counted.count > 0 ? std::optional<double>(counted.fps) : std::nullopt, effects, gpus);
        if (lines.empty())
            return;
        if (!hudLogged)
        {
            hudLogged = true;
            Logger::info("HUD shown while the overlay is closed: " + std::to_string(lines.size()) + (lines.size() == 1 ? " line (" : " lines (") +
                         settingsManager.getHudItems() + ")");
        }
        if (!hudGpuLogged && !gpus.empty())
        {
            hudGpuLogged = true;
            for (const HudGpu& gpu : gpus)
                Logger::info("HUD GPU line: " + hudGpuLine(gpu, gpus.size() > 1));
        }
        const float margin = ui::Size::groupGap * s;
        ImGui::SetNextWindowPos(ImVec2(margin, margin), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, palette.panel);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ui::Size::gap * s, ui::Size::gap * 0.5f * s));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, ui::Size::surface * s);
        ImGui::Begin("vkDaedalus HUD", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing
                         | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize);
        for (size_t i = 0; i < lines.size(); i++)
            ImGui::TextColored(i == 0 ? palette.bright : palette.secondary, "%s", lines[i].c_str());
        ImGui::End();
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor();
    }
}
