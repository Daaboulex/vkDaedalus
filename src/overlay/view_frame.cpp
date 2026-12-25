#include "overlay/imgui_overlay.hpp"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <string>

#include "imgui.h"
#include "effects/effect_registry.hpp"
#include "latency_stats.hpp"
#include "overlay/frame_draw.hpp"
#include "overlay/frame_generation_rows.hpp"
#include "overlay/motion.hpp"
#include "overlay/ui_map.hpp"
#include "overlay/widgets.hpp"
#include "settings_manager.hpp"
#include "input_blocker.hpp"
#include "logger.hpp"

namespace vkBasalt
{
    namespace
    {
        ImVec4 seeThrough(const ImVec4& colour, float opacity)
        {
            return ImVec4(colour.x, colour.y, colour.z, colour.w * opacity);
        }

        void drawRailItem(const char* label, const char* shown, const LayoutRect& rect, Icon icon, bool selected, bool dim, bool warns, const std::string& tip, float s,
                          ImFont* font, const OverlayPalette& palette, bool& clicked)
        {
            clicked = ui::railItem(label, rect, selected).clicked;
            if (!selected && !tip.empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip))
            {
                ImGui::SetNextWindowPos(ImVec2(rect.right() + 4.0f * s, rect.y + rect.h * 0.5f), ImGuiCond_Always, ImVec2(0.0f, 0.5f));
                ImGui::BeginTooltip();
                ImGui::PushTextWrapPos(ImGui::GetFontSize() * 24.0f);
                ImGui::TextUnformatted(tip.c_str());
                ImGui::PopTextWrapPos();
                ImGui::EndTooltip();
            }
            ImDrawList*  list    = ImGui::GetWindowDrawList();
            const float  side    = 22.0f * s;
            const float  size    = FontSize::caption * s;
            const float  centre  = rect.x + rect.w * 0.5f;
            const float  iconTop = rect.y + 9.0f * s;
            const ImVec2 extent  = font->CalcTextSizeA(size, FLT_MAX, 0.0f, shown);
            drawIcon(list, icon, ImVec2(centre - side * 0.5f, iconTop), side, ImGui::GetColorU32(dim ? palette.disabled : selected ? palette.accent : palette.secondary));
            list->AddText(font, size, ImVec2(centre - extent.x * 0.5f, iconTop + side + 3.0f * s),
                          ImGui::GetColorU32(dim ? palette.disabled : selected ? palette.bright : palette.muted), shown);
            if (warns)
                list->AddCircleFilled(ImVec2(centre + side * 0.5f + 3.0f * s, iconTop + 2.0f * s), 3.0f * s, ImGui::GetColorU32(palette.warn));
        }
    }

    DesktopScale ImGuiOverlay::desktopScale() const
    {
        ScaleInputs inputs;
        if (settingsManager.getOverlaySizePercent() > 0)
            inputs.chosen = static_cast<float>(settingsManager.getOverlaySizePercent()) / 100.0f;
        inputs.waylandOutputs  = desktopOutputs;
        inputs.xftDpi          = desktopXftDpi;
        inputs.swapchainWidth  = currentWidth;
        inputs.swapchainHeight = currentHeight;
        return resolveDesktopScale(inputs);
    }

    void ImGuiOverlay::applyLook(float scale)
    {
        if (!colours.follow(settingsManager.getPalette(), settingsManager.getAccent()) && scale == appliedScale)
            return;
        applyOverlayStyle(baseStyle, activePalette());
        scaleOverlayStyle(ImGui::GetStyle(), baseStyle, scale);
        appliedScale = scale;
    }

    void ImGuiOverlay::buildFrame(const KeyboardState& keyboard)
    {
        ImGuiIO& io        = ImGui::GetIO();
        io.MouseDrawCursor = true;
        if (pEffectRegistry)
            pEffectRegistry->clearEditedParameters();
        refreshFrameGenerationFile(false);
        refreshMakoFile(false);
        refreshMakoStatus();
        const FrameGenerationState fg      = frameGenerationState();
        const bool                 scaling = fg.layer == FrameGenerationLayer::Mako && !fg.notInstalled
                             && (makoLayerLoaded() || !frameGenerationLayerDisabledBy(FrameGenerationLayer::Mako));
        if (!scaling && openSection == OverlaySection::Scaling)
            openSection = OverlaySection::FrameGeneration;
        const std::vector<OverlayWarning> warnings = overlayWarnings();
        const FrameLayout layout = frameLayout(io.DisplaySize.x, io.DisplaySize.y, desktopScale().scale, scaling ? 9 : 8, warnings.size());
        applyLook(layout.scale);
        ui::beginFrame(fonts);
        const OverlayPalette& palette = activePalette();

        frameShown = approach(frameShown, 1.0f, io.DeltaTime, Motion::openSeconds);

        const float opacity = static_cast<float>(settingsManager.getOverlayOpacityPercent()) / 100.0f;
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, frameShown);
        ImGui::SetNextWindowPos(topLeft(layout.panel), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(layout.panel.w, layout.panel.h), ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::Begin("vkDaedalus", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
                         | ImGuiWindowFlags_NoBringToFrontOnFocus);
        ImGui::PopStyleVar(2);

        processShaderTest();
        takeSearchedPacks();
        takePickerFolder();
        ImDrawList*  list  = ImGui::GetWindowDrawList();
        const ImU32  bar   = ImGui::GetColorU32(seeThrough(palette.bar, opacity));
        const ImU32  line  = ImGui::GetColorU32(palette.line);
        const ImVec2 inner = topLeft(layout.status);
        list->AddRectFilled(topLeft(layout.header), bottomRight(layout.header), bar);
        list->AddRectFilled(topLeft(layout.rail), bottomRight(layout.rail), bar);
        list->AddRectFilled(inner, bottomRight(layout.warnings), ImGui::GetColorU32(seeThrough(palette.panel, opacity)));
        list->AddLine(ImVec2(0.0f, inner.y), ImVec2(layout.panel.right(), inner.y), line);
        list->AddLine(ImVec2(inner.x, layout.status.bottom()), ImVec2(layout.panel.right(), layout.status.bottom()), line);
        renderFrameHeader(layout, palette);
        renderRail(layout, palette, fg);
        renderStatusLine(layout, palette);
        renderWarnings(layout, warnings, palette);
        ImGui::End();

        if (openSection)
        {
            const LayoutRect& card = layout.card;
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, frameShown);
            ImGui::SetNextWindowPos(topLeft(card), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(card.w, card.h), ImGuiCond_Always);
            ImGui::SetNextWindowBgAlpha(opacity);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ui::px(ui::Size::cardPadX), ui::px(ui::Size::cardPadY)));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
            ImGui::Begin("vkDaedalus card", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
            ImGui::PopStyleVar(3);
            ImGui::PushTextWrapPos(0.0f);
            if (pathPicker && pathPicker->section == *openSection)
                renderPathPicker();
            else
                renderPage(*openSection, keyboard);
            ImGui::PopTextWrapPos();
            ImGui::End();
            ImGui::PopStyleVar();
        }

        if (openSection != OverlaySection::Debug && Logger::isHistoryEnabled())
            Logger::setHistoryEnabled(false);
        ImGui::PopStyleVar();
    }

    void ImGuiOverlay::renderPage(OverlaySection section, const KeyboardState& keyboard)
    {
        switch (section)
        {
            case OverlaySection::Effects:
                if (inSelectionMode)
                    renderAddEffectsView();
                else
                    renderMainView(keyboard);
                break;
            case OverlaySection::FrameGeneration: renderFrameGenerationView(); break;
            case OverlaySection::Scaling: renderScalingView(); break;
            case OverlaySection::Gpus: renderGpusView(); break;
            case OverlaySection::Performance: renderLatencyView(); break;
            case OverlaySection::Shaders: renderShaderManagerView(); break;
            case OverlaySection::Keys: renderKeysCard(keyboard); break;
            case OverlaySection::Settings: renderSettingsView(); break;
            case OverlaySection::Debug: renderDebugView(); break;
        }
    }

    void ImGuiOverlay::renderFrameHeader(const FrameLayout& layout, const OverlayPalette& palette)
    {
        ImDrawList*       list  = ImGui::GetWindowDrawList();
        const float       s     = layout.scale;
        const LayoutRect& bar   = layout.header;
        const float       side  = ui::Size::control * s;
        const float       top   = bar.y + (bar.h - side) * 0.5f;
        const float       wing  = 26.0f * s;
        const float       brand = FontSize::tile * s;
        const float       left  = bar.x + 14.0f * s;
        drawWing(list, ImVec2(left, bar.y + (bar.h - wing) * 0.5f), wing, palette);
        list->AddText(fonts.heading, brand, ImVec2(left + wing + ui::Size::gap * s, bar.y + (bar.h - brand) * 0.5f), ImGui::GetColorU32(palette.text), "vkDaedalus");

        const auto drawGlyph = [&](Icon icon, const LayoutRect& rect, float size) {
            drawIcon(list, icon, ImVec2(rect.x + (rect.w - size) * 0.5f, rect.y + (rect.h - size) * 0.5f), size, ImGui::GetColorU32(palette.text));
        };
        const LayoutRect close{bar.right() - ui::Size::gap * s - side, top, side, side};
        const TileState  closeState = ui::pressable("Close##frame", close, ui::Kind::Quiet);
        ImGui::SetItemTooltip("Close (%s)", settingsManager.getOverlayKey().c_str());
        drawGlyph(Icon::Close, close, 18.0f * s);
        if (closeState.clicked)
            closeRequested = true;

        const std::string previewKey = settingsManager.getPreviewKey();
        const LayoutRect  preview{close.x - side, top, side, side};
        const TileState   previewState = ui::pressable("Preview", preview, ui::Kind::Quiet);
        if (!previewState.held)
            ImGui::SetItemTooltip(isInputBlocked() ? "Hold this button or %s: the overlay hides, the game still gets no input" : "Hold this button or %s: the overlay hides", previewKey.c_str());
        drawGlyph(Icon::Eye, preview, 18.0f * s);
        if (previewState.held)
            previewingByMouse = true;

        const float width = 160.0f * s;
        renderProfilePicker({preview.x - ui::Size::gap * s - width, top, width, side}, palette);
    }

    void ImGuiOverlay::renderStatusLine(const FrameLayout& layout, const OverlayPalette& palette)
    {
        const FrameStats                    stats      = frameStats(latency.lastSecondMs);
        const std::optional<uint32_t>       multiplier = frameGenerationMultiplierHere();
        const std::optional<AdaptiveTarget> adaptive   = frameGenerationAdaptiveHere();
        const std::string                   rate       = stats.count > 0 ? rateLine(stats.fps, multiplier, adaptive,
                                                                                    (multiplier || adaptive) && effectsRunAfterFrameGeneration(pLogicalDevice->frameGenerationPlace))
                                                                         : "";
        const LayoutRect& line = layout.status;
        const float       size = FontSize::small * layout.scale;
        const float       pad  = ui::Size::cardPadX * layout.scale;
        const float       y    = line.y + (line.h - size) * 0.5f;
        const float       right = line.right() - pad;
        const float       rateX = right - fonts.body->CalcTextSizeA(size, FLT_MAX, 0.0f, rate.c_str()).x;
        ui::textWithin(ImVec2(line.x + pad, y), rateX - ui::Size::gap * layout.scale, activeGameName.empty() ? "This program" : activeGameName, palette.muted, FontSize::small);
        ui::textWithin(ImVec2(rateX, y), right, rate, palette.secondary, FontSize::small);
    }

    ImGuiOverlay::EffectsRunning ImGuiOverlay::effectsRunning()
    {
        EffectsRunning running;
        for (const std::string& name : getSelectedEffects())
        {
            if (pEffectRegistry && !pEffectRegistry->isEffectEnabled(name))
                continue;
            running.on++;
            if (!pEffectRegistry || (!pEffectRegistry->hasEffectFailed(name) && pEffectRegistry->getEffectOnDevice(name, pLogicalDevice).leftOut.empty()))
                running.run++;
        }
        return running;
    }

    void ImGuiOverlay::renderRail(const FrameLayout& layout, const OverlayPalette& palette, const FrameGenerationState& fg)
    {
        const EffectsRunning running    = effectsRunning();
        const size_t         effectsOn  = running.on;
        const size_t         effectsRun = running.run;
        const bool        effectsShort = effectsRun < effectsOn;
        const std::string effectsLine  = !state.effectsEnabled ? "Off"
                                       : effectsShort         ? std::to_string(effectsRun) + " of " + std::to_string(effectsOn) + " on"
                                                              : std::to_string(effectsOn) + " on";

        const bool         mako      = fg.layer == FrameGenerationLayer::Mako;
        const std::string  layerName = mako ? "MAKO" : "lsfg-vk";
        const MakoProfile* makoInUse = mako && fg.blocker.empty() ? makoProfileInUse() : nullptr;
        const MakoSettings* makoSet  = makoInUse ? &makoSettingsFor(*makoInUse, powerSupplies.source) : nullptr;
        std::string        fgLine    = "Off";
        std::string        fgTip     = fg.blocker;
        bool               fgWarns   = false;
        if (!fg.blocker.empty())
        {
            fgLine = fg.notInstalled ? "Not installed" : "Unavailable";
        }
        else if (!fg.unavailable.empty())
        {
            fgLine = mako ? "MAKO, needs a model" : "Unavailable";
            fgTip  = fg.unavailable;
            fgWarns = true;
        }
        else if (!fg.paused.empty())
        {
            fgLine = layerName + ", paused";
            fgTip  = fg.paused;
            fgWarns = true;
        }
        else if (fg.on && fg.live)
        {
            fgLine = layerName + " " + (makoSet ? (makoSet->adaptive ? std::string("adaptive") : std::to_string(makoSet->multiplier) + "x")
                                                : std::to_string(frameGenerationProfileInUse()->multiplier) + "x");
        }
        else if (fg.on)
        {
            fgLine = layerName + (fg.loadsNextLaunch ? ", next launch" : ", needs vkdaedalus-run");
            fgWarns = true;
        }
        std::string  scalingLine = "Off";
        std::string  scalingTip  = fg.blocker;
        bool         scalingWarns = false;
        if (!fg.blocker.empty())
        {
            scalingLine = "Unavailable";
        }
        else if (const MakoScalingShown scaling = mako ? makoScaling() : MakoScalingShown{}; scaling.run != MakoScalingRun::Off)
        {
            const bool scales = scaling.run == MakoScalingRun::Scaling;
            scalingLine       = scales                                       ? scaling.detail
                                : scaling.run == MakoScalingRun::NotScaling ? "Not scaling"
                                : scaling.run == MakoScalingRun::NoStatus   ? "No status file"
                                : fg.loadsNextLaunch                        ? "Next launch"
                                                                            : "Needs vkdaedalus-run";
            scalingTip        = scales || scaling.run == MakoScalingRun::NotStarted ? "" : scaling.detail;
            scalingWarns      = !scales;
        }
        const size_t gpusRunning = 1 + static_cast<size_t>(std::count_if(state.gpus.begin(), state.gpus.end(),
                                                                       [](const OverlayGpu& gpu) { return gpu.number != gameGpu && gpu.runsChain; }));
        const size_t      gpuTotal = std::max<size_t>(1, state.gpus.size()) + state.addableGpus.size();
        const std::string gpuLine  = gpusInUseLine(gpusRunning, gpuTotal);

        const bool        scaled = layout.sectionCount == 9;
        const std::string states = "Frame generation entry: " + fgLine + (fgTip.empty() ? "" : " (" + fgTip + ")") + (scaled ? "; Scaling entry: " + scalingLine + (scalingTip.empty() || scalingTip == fgTip ? "" : " (" + scalingTip + ")") : "; no Scaling entry");
        if (states != tilesLogged)
        {
            tilesLogged = states;
            Logger::debug(states);
        }

        struct Entry
        {
            OverlaySection section;
            const char*    label;
            const char*    shown;
            Icon           icon;
            std::string    line;
            std::string    why;
            bool           dim   = false;
            bool           warns = false;
        };
        std::vector<Entry> entries = {{OverlaySection::Effects, "Effects", "Effects", Icon::Sliders, effectsLine, "", false, effectsShort && state.effectsEnabled},
                                      {OverlaySection::FrameGeneration, "Frame generation", "Frame gen", Icon::Frames, fgLine, fgTip, !fg.blocker.empty(), fgWarns},
                                      {OverlaySection::Gpus, "GPUs", gpuTotal == 1 ? "GPU" : "GPUs", Icon::Chip, gpuLine, ""},
                                      {OverlaySection::Performance, "Performance", "Performance", Icon::Chart, "", ""},
                                      {OverlaySection::Shaders, "Shaders", "Shaders", Icon::Layers, "", ""},
                                      {OverlaySection::Debug, "Debug", "Debug", Icon::Bug, "", ""},
                                      {OverlaySection::Keys, "Keys", "Keys", Icon::Keyboard, "", ""},
                                      {OverlaySection::Settings, "Settings", "Settings", Icon::Gear, "", ""}};
        if (scaled)
            entries.insert(entries.begin() + 2, Entry{OverlaySection::Scaling, "Scaling", "Scaling", Icon::Scale, scalingLine, scalingTip, !fg.blocker.empty(), scalingWarns});
        for (size_t i = 0; i < entries.size() && i < layout.sectionCount; i++)
        {
            const Entry&      entry   = entries[i];
            const std::string tip     = entry.line.empty() ? "" : std::string(entry.label) + ": " + entry.line + (entry.why.empty() ? "" : "\n" + entry.why);
            bool              clicked = false;
            drawRailItem(entry.label, entry.shown, layout.sections[i], entry.icon, openSection == entry.section, entry.dim, entry.warns, tip, layout.scale, fonts.body, palette, clicked);
            if (clicked)
                openSection = entry.section;
        }
    }
}
