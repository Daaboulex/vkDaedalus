#include "imgui_overlay.hpp"

#include "overlay/hud.hpp"
#include "overlay/overlay_style.hpp"
#include "overlay/palette_names.hpp"
#include "overlay/ui_map.hpp"
#include "overlay/frame_draw.hpp"
#include "overlay/widgets.hpp"
#include "settings_manager.hpp"
#include "chain_rows.hpp"
#include "effects/effect_registry.hpp"
#include "input_blocker.hpp"
#include "logger.hpp"
#include "format.hpp"
#include "reshade_compile_defines.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <string>
#include <utility>

#include "imgui.h"

namespace vkBasalt
{
    std::vector<ImGuiOverlay::LayerKeyBinding> ImGuiOverlay::layerKeyBindings()
    {
        return {
            {"Toggle overlay", "Shows or hides this overlay", settingsManager.getOverlayKey(), [](const std::string& key) { settingsManager.setOverlayKey(key); }, KeyBinding::Overlay},
            {"Toggle effects", "Turns every effect on or off", settingsManager.getToggleKey(), [](const std::string& key) { settingsManager.setToggleKey(key); }, KeyBinding::Toggle},
            {"Apply", "Same as Apply on the Effects page", settingsManager.getReloadKey(),
             [](const std::string& key) { settingsManager.setReloadKey(key); }, KeyBinding::Reload},
            {"Toggle frame generation", "Turns the profile's frame generation off, and back on, while the game runs", settingsManager.getFrameGenerationKey(),
             [](const std::string& key) { settingsManager.setFrameGenerationKey(key); }, KeyBinding::FrameGeneration},
            {"Hold to preview", isInputBlocked() ? "While held, the overlay hides and the game still gets no input" : "While held, the overlay hides", settingsManager.getPreviewKey(),
             [](const std::string& key) { settingsManager.setPreviewKey(key); }, KeyBinding::Preview}};
    }

    std::vector<KeyUse> ImGuiOverlay::keysInUse() const
    {
        std::vector<KeyUse> uses;
        for (const LayerKeyBinding& binding : layerKeyBindings())
            uses.push_back({binding.label, binding.key});
        if (pEffectRegistry)
            for (const auto& [row, key] : pEffectRegistry->rowKeys())
                uses.push_back({rowKeyAction(rowLabelOf(row, pEffectRegistry->techniquesOf(row))), key});
        return uses;
    }

    void ImGuiOverlay::renderKeysCard(const KeyboardState& keyboard)
    {
        const OverlayPalette&               palette  = activePalette();
        const std::vector<LayerKeyBinding> bindings = layerKeyBindings();

        ui::heading("Keys");
        if (!keyBindingProblem.empty())
        {
            ImGui::SameLine();
            ui::badge({Tone::Warn, Icon::Warning, keyBindingProblem});
        }
        const float keyWidth = ui::px(150.0f);
        const auto  row      = [&](const LayerKeyBinding& binding) {
            ui::panelRow();
            ImGui::PushID(binding.label);
            const bool listening = listeningForKey == binding.id;
            ui::label(binding.label);
            ImGui::SetItemTooltip("%s", binding.tooltip);
            ui::alignRight(keyWidth);
            const ImVec4 focus = palette.accent;
            if (ui::button(listening ? "Press a key..." : binding.key.c_str(), ui::Kind::Secondary, keyWidth, listening ? &focus : nullptr))
                listeningForKey = listening ? KeyBinding::None : binding.id;
            ImGui::SetItemTooltip(listening ? "Click again to cancel" : "Click, then press the new key");
            if (listening && !keyboard.lastKeyName.empty())
            {
                std::vector<KeyUse> others = keysInUse();
                std::erase_if(others, [&](const KeyUse& use) { return use.action == binding.label; });
                const std::string taken = keyTakenBy(keyboard.lastKeyName, others);
                listeningForKey         = KeyBinding::None;
                if (!taken.empty())
                    keyBindingProblem = keyboard.lastKeyName + " is " + taken;
                else
                {
                    keyBindingProblem.clear();
                    binding.set(keyboard.lastKeyName);
                    saveOverlaySettings();
                }
            }
            ImGui::PopID();
        };
        const auto group = [&](const char* caption, std::initializer_list<size_t> members) {
            ui::sectionLabel(caption);
            ui::beginPanel();
            for (const size_t i : members)
                row(bindings[i]);
            ui::endPanel();
        };
        ui::beginScrollArea("##keysbody");
        group("Overlay", {0, 4});
        ui::groupGap();
        group("In the game", {1, 3, 2});
        ui::endScrollArea();

        ui::footer();
        ui::footerNote("Saved for every game", ui::buttonWidth("Reset all"));
        ui::alignRight(ui::buttonWidth("Reset all"));
        if (ui::button("Reset all"))
        {
            const VkBasaltSettings defaults;
            settingsManager.setOverlayKey(defaults.overlayKey);
            settingsManager.setToggleKey(defaults.toggleKey);
            settingsManager.setReloadKey(defaults.reloadKey);
            settingsManager.setPreviewKey(defaults.previewKey);
            settingsManager.setFrameGenerationKey(defaults.frameGenerationKey);
            listeningForKey = KeyBinding::None;
            keyBindingProblem.clear();
            saveOverlaySettings();
        }
        ImGui::SetItemTooltip("Back to %s, %s, %s, %s and %s", VkBasaltSettings{}.overlayKey.c_str(), VkBasaltSettings{}.toggleKey.c_str(), VkBasaltSettings{}.reloadKey.c_str(),
                              VkBasaltSettings{}.frameGenerationKey.c_str(), VkBasaltSettings{}.previewKey.c_str());
    }

    void ImGuiOverlay::renderSettingsView()
    {
        ui::heading("Settings");
        ui::beginScrollArea("##settingsbody");

        ui::sectionLabel("Interface");
        ui::beginPanel();
        const DesktopScale desktop = desktopScale();
        ui::panelRow();
        ui::label("Size");
        ui::alignRight(ui::px(ui::Size::controlWidth));
        const int   chosen = settingsManager.getOverlaySizePercent();
        ScaleInputs desktopOnly;
        desktopOnly.waylandOutputs     = desktopOutputs;
        desktopOnly.xftDpi             = desktopXftDpi;
        desktopOnly.swapchainWidth     = currentWidth;
        desktopOnly.swapchainHeight    = currentHeight;
        const DesktopScale fromDesktop = resolveDesktopScale(desktopOnly);
        char               desktopLabel[48];
        std::snprintf(desktopLabel, sizeof(desktopLabel), "Desktop (%.0f%%)", fromDesktop.scale * 100.0f);
        const std::string current = chosen > 0 ? std::to_string(chosen) + "%" : desktopLabel;
        if (ui::beginCombo("##overlaySize", current.c_str(), ui::px(ui::Size::controlWidth)))
        {
            if (ui::option(desktopLabel, chosen == 0))
            {
                settingsManager.setOverlaySizePercent(0);
                saveOverlaySettings();
            }
            for (int size : {75, 100, 125, 150, 175, 200})
                if (ui::option((std::to_string(size) + "%").c_str(), chosen == size))
                {
                    settingsManager.setOverlaySizePercent(size);
                    saveOverlaySettings();
                }
            ui::endCombo();
        }
        ImGui::SetItemTooltip("%s", fromDesktop.source == ScaleSource::WaylandOutput ? "Desktop: the scale of the display the game is on"
                                    : fromDesktop.source == ScaleSource::XftDpi      ? "Desktop: X11's DPI setting; a game KWin already scales is not scaled again"
                                                                                     : "Desktop: no scale was found, so 100% is used");
        if (ui::resetMark("Size", chosen != VkBasaltSettings{}.overlaySizePercent, "Desktop"))
        {
            settingsManager.setOverlaySizePercent(VkBasaltSettings{}.overlaySizePercent);
            saveOverlaySettings();
        }
        if (desktop.scale != fromDesktop.scale && chosen == 0)
            ui::notef("Shown at %.0f%%, the most that fits", desktop.scale * 100.0f);

        int               opacity       = settingsManager.getOverlayOpacityPercent();
        const std::string opacityShown = std::to_string(opacity) + "%";
        ui::sliderRowBegin("Opacity", opacityShown.c_str());
        if (ui::sliderInt("##overlayOpacity", &opacity, OVERLAY_OPACITY_PERCENT_RANGE.lowest, OVERLAY_OPACITY_PERCENT_RANGE.highest, ImGuiSliderFlags_AlwaysClamp))
            settingsManager.setOverlayOpacityPercent(opacity);
        if (ImGui::IsItemDeactivatedAfterEdit())
            saveOverlaySettings();
        ImGui::SetItemTooltip("How much of the game shows through the panel; its buttons and lists stay solid");
        ui::sliderRowEnd(opacityShown.c_str());
        if (ui::resetMark("Opacity", opacity != VkBasaltSettings{}.overlayOpacityPercent, std::to_string(VkBasaltSettings{}.overlayOpacityPercent) + "%"))
        {
            settingsManager.setOverlayOpacityPercent(VkBasaltSettings{}.overlayOpacityPercent);
            saveOverlaySettings();
        }

        int               sdrWhite      = settingsManager.getSdrWhiteNits();
        const std::string sdrWhiteShown = std::to_string(sdrWhite) + " nits";
        ui::sliderRowBegin("HDR brightness", sdrWhiteShown.c_str());
        if (ui::sliderInt("##overlaySdrWhite", &sdrWhite, OVERLAY_SDR_WHITE_NITS_RANGE.lowest, OVERLAY_SDR_WHITE_NITS_RANGE.highest, ImGuiSliderFlags_AlwaysClamp))
            settingsManager.setSdrWhiteNits(sdrWhite);
        if (ImGui::IsItemDeactivatedAfterEdit())
            saveOverlaySettings();
        ImGui::SetItemTooltip("How bright the overlay's white is in an HDR game, in nits. Vulkan does not report the display's own level for SDR white,\n"
                              "so the default is 203, the reference white of ITU-R BT.2408. An SDR game does not use it.");
        ui::sliderRowEnd(sdrWhiteShown.c_str());
        if (ui::resetMark("HDR brightness", sdrWhite != VkBasaltSettings{}.overlaySdrWhiteNits, std::to_string(VkBasaltSettings{}.overlaySdrWhiteNits) + " nits"))
        {
            settingsManager.setSdrWhiteNits(VkBasaltSettings{}.overlaySdrWhiteNits);
            saveOverlaySettings();
        }

        const LaunchNotice notice      = settingsManager.getLaunchNotice();
        const char*        noticeShown = launchNoticeChoices[0].shown;
        for (const auto& [choice, words] : launchNoticeChoices)
            if (choice == notice)
                noticeShown = words;
        ui::panelRow();
        ui::label("Launch notice");
        ImGui::SetItemTooltip("The card at the top that says vkDaedalus loaded, its profile and effects, for 5 seconds after a game starts");
        ui::alignRight(ui::px(ui::Size::controlWidth));
        const bool noticeFromEnvironment = launchNoticeFromEnvironment().has_value();
        ImGui::BeginDisabled(noticeFromEnvironment);
        if (ui::beginCombo("##launchNotice", noticeShown, ui::px(ui::Size::controlWidth)))
        {
            for (const auto& [choice, words] : launchNoticeChoices)
                if (ui::option(words, choice == notice))
                {
                    settingsManager.setLaunchNotice(choice);
                    saveOverlaySettings();
                }
            ui::endCombo();
        }
        ImGui::EndDisabled();
        ImGui::SetItemTooltip(noticeFromEnvironment ? "VKDAEDALUS_LAUNCH_NOTICE sets the notice for this run, over this setting."
                                                    : "Saved for every game. VKDAEDALUS_LAUNCH_NOTICE overrides it for one run.");
        if (ui::resetMark("Launch notice", notice != VkBasaltSettings{}.launchNotice, launchNoticeChoices[0].shown))
        {
            settingsManager.setLaunchNotice(VkBasaltSettings{}.launchNotice);
            saveOverlaySettings();
        }

        const auto recolour = [&](const std::string& scheme, const std::string& accent) {
            settingsManager.setPalette(scheme);
            settingsManager.setAccent(accent);
        };
        std::string_view paletteShown = paletteNames[0].shown;
        for (const PaletteName& name : paletteNames)
            if (name.word == settingsManager.getPalette())
                paletteShown = name.shown;
        ui::panelRow();
        ui::label("Colours");
        ImGui::SetItemTooltip("The overlay's colour scheme. KDE desktop takes the colours Plasma uses, read when you pick it and when\nthe overlay first draws; where there are none, or they are too light, it draws dark Breeze.");
        ui::alignRight(ui::px(ui::Size::controlWidth));
        if (ui::beginCombo("##palette", std::string(paletteShown).c_str(), ui::px(ui::Size::controlWidth)))
        {
            for (const PaletteName& name : paletteNames)
                if (ui::option(std::string(name.shown).c_str(), name.word == settingsManager.getPalette()))
                {
                    recolour(std::string(name.word), settingsManager.getAccent());
                    saveOverlaySettings();
                }
            ui::endCombo();
        }
        if (ui::resetMark("Colours", settingsManager.getPalette() != VkBasaltSettings{}.palette, std::string(paletteNames[0].shown)))
        {
            recolour(VkBasaltSettings{}.palette, settingsManager.getAccent());
            saveOverlaySettings();
        }

        const std::optional<uint32_t> ownAccent = accentFrom(settingsManager.getAccent());
        const ImVec4                  shown     = ownAccent ? hexColour(*ownAccent) : activePalette().accent;
        float                         picked[3] = {shown.x, shown.y, shown.z};
        ui::panelRow();
        ui::label("Accent");
        ImGui::SetItemTooltip("The colour of switches, sliders and what is chosen, over any scheme.\nIt is lightened or darkened where it would not read.");
        ui::alignRight(ui::px(ui::Size::controlWidth));
        const bool recoloured = ui::colourChoice("Accent", picked, ui::px(ui::Size::controlWidth));
        if (recoloured)
        {
            const auto byte = [](float c) { return static_cast<int>(std::lround(std::clamp(c, 0.0f, 1.0f) * 255.0f)); };
            char       hex[7];
            std::snprintf(hex, sizeof(hex), "%02x%02x%02x", byte(picked[0]), byte(picked[1]), byte(picked[2]));
            recolour(settingsManager.getPalette(), hex);
            accentUnsaved = true;
        }
        if (accentUnsaved && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            accentUnsaved = false;
            saveOverlaySettings();
        }
        if (ui::resetMark("Accent", ownAccent.has_value(), "the scheme's own"))
        {
            recolour(settingsManager.getPalette(), "");
            saveOverlaySettings();
        }

        const bool                 hud   = settingsManager.getHud();
        const std::vector<HudItem> items = hudItemsFrom(settingsManager.getHudItems()).value_or(hudPresets().front().items);
        std::string                hudShown = "Off";
        if (hud)
        {
            hudShown = "Custom";
            for (const HudPreset& preset : hudPresets())
                if (preset.items == items)
                    hudShown = std::string(preset.shown);
        }
        ui::panelRow();
        ui::label("HUD");
        ImGui::SetItemTooltip("Figures at the top left while the overlay is closed, in Steam's levels; Off draws nothing");
        ui::alignRight(ui::px(ui::Size::controlWidth));
        if (ui::beginCombo("##hud", hudShown.c_str(), ui::px(ui::Size::controlWidth)))
        {
            if (ui::option("Off", !hud))
            {
                settingsManager.setHud(false);
                saveOverlaySettings();
            }
            for (const HudPreset& preset : hudPresets())
                if (ui::option(std::string(preset.shown).c_str(), hud && preset.items == items))
                {
                    settingsManager.setHud(true);
                    settingsManager.setHudItems(hudItemsWord(preset.items));
                    saveOverlaySettings();
                }
            ui::menuSeparator();
            for (const HudItemName& name : hudItemNames)
            {
                bool on = hud && std::find(items.begin(), items.end(), name.item) != items.end();
                if (ui::menuCheckbox((std::string(name.shown) + "##hudItem").c_str(), &on))
                {
                    std::vector<HudItem> next = hud ? items : std::vector<HudItem>{};
                    if (on)
                        next.push_back(name.item);
                    else
                        next.erase(std::remove(next.begin(), next.end(), name.item), next.end());
                    if (!next.empty())
                    {
                        settingsManager.setHud(true);
                        settingsManager.setHudItems(hudItemsWord(next));
                        saveOverlaySettings();
                    }
                }
                if (name.item == HudItem::Fps)
                    ImGui::SetItemTooltip("The game's frames over the last second, and the shown frames while frame generation runs");
                if (name.item == HudItem::EffectsTime)
                    ImGui::SetItemTooltip("The effects on every GPU with the trip there and back.\nNeeds Per-effect GPU timing on the Performance page, and no effect after the trip.");
                if (name.item == HudItem::GpuUsage)
                    ImGui::SetItemTooltip("How busy the game's GPU is, and each GPU your effects run on, read once a second.\nWhere the driver has no figure for the whole GPU, as on Intel and Apple, it is this game's own use.");
            }
            ui::endCombo();
        }
        if (ui::resetMark("HUD", hud != VkBasaltSettings{}.hud, "Off"))
        {
            settingsManager.setHud(VkBasaltSettings{}.hud);
            settingsManager.setHudItems(VkBasaltSettings{}.hudItems);
            saveOverlaySettings();
        }

        ui::endPanel();

        ui::groupGap();
        ui::sectionLabel("Effects");
        ui::beginPanel();
        ui::panelRow();
        ui::label("Effect limit");
        const double bytesPerPixel = reshadeColorBitDepth(convertToUNORM(currentFormat)) == 16 ? 8.0 : 4.0;
        const double bytesPerSlot  = static_cast<double>(currentImageCount) * currentWidth * currentHeight * bytesPerPixel;
        const int    fullChainMB   = static_cast<int>(settingsManager.getMaxEffects() * bytesPerSlot / (1024.0 * 1024.0));
        ImGui::SetItemTooltip("The most effects the chain can hold; applies at the next rebuild.\nAn effect past it is left out and marked, and adding one past it is refused.\n"
                              "A full chain takes about %d MB at %ux%u: one image per effect and swapchain image, and ReShade effects' own textures on top.",
                              fullChainMB, currentWidth, currentHeight);
        ui::alignRight(2.0f * ui::px(ui::Size::control) + ui::px(52.0f) + 2.0f * ImGui::GetStyle().ItemSpacing.x);
        int maxEffectsVal = settingsManager.getMaxEffects();
        if (ui::intField("##maxEffects", &maxEffectsVal, MAX_EFFECTS_RANGE.lowest, MAX_EFFECTS_RANGE.highest))
        {
            settingsManager.setMaxEffects(maxEffectsVal);
            saveOverlaySettings();
        }
        if (ui::resetMark("Effect limit", maxEffectsVal != VkBasaltSettings{}.maxEffects, std::to_string(VkBasaltSettings{}.maxEffects)))
        {
            settingsManager.setMaxEffects(VkBasaltSettings{}.maxEffects);
            saveOverlaySettings();
        }

        ui::panelRow();
        bool autoApply = settingsManager.getAutoApply();
        if (ui::toggle("Apply automatically", &autoApply))
        {
            settingsManager.setAutoApply(autoApply);
            saveOverlaySettings();
        }
        ImGui::SetItemTooltip("An effect change rebuilds shortly after it, open or closed. Off: changes wait for Apply.");
        if (ui::resetMark("Apply automatically", autoApply != VkBasaltSettings{}.autoApply, VkBasaltSettings{}.autoApply ? "on" : "off"))
        {
            settingsManager.setAutoApply(VkBasaltSettings{}.autoApply);
            saveOverlaySettings();
        }

        ImGui::BeginDisabled(!autoApply);
        int               delay      = settingsManager.getAutoApplyDelayMs();
        const std::string delayShown = std::to_string(delay) + " ms";
        ui::sliderRowBegin("Rebuild after", delayShown.c_str());
        if (ui::sliderInt("##autoApplyDelay", &delay, AUTO_APPLY_DELAY_MS_RANGE.lowest, AUTO_APPLY_DELAY_MS_RANGE.highest, ImGuiSliderFlags_AlwaysClamp))
            settingsManager.setAutoApplyDelayMs(delay);
        if (ImGui::IsItemDeactivatedAfterEdit())
            saveOverlaySettings();
        ImGui::SetItemTooltip("How long after the last change the rebuild starts");
        ui::sliderRowEnd(delayShown.c_str());
        ImGui::EndDisabled();
        if (ui::resetMark("Rebuild after", delay != VkBasaltSettings{}.autoApplyDelayMs, std::to_string(VkBasaltSettings{}.autoApplyDelayMs) + " ms"))
        {
            settingsManager.setAutoApplyDelayMs(VkBasaltSettings{}.autoApplyDelayMs);
            saveOverlaySettings();
        }

        ui::panelRow();
        bool liveReshadeUniforms = settingsManager.getLiveReshadeUniforms();
        if (ui::toggle("Instant ReShade sliders", &liveReshadeUniforms))
        {
            settingsManager.setLiveReshadeUniforms(liveReshadeUniforms);
            saveOverlaySettings();
            applyRequested = true;
        }
        ImGui::SetItemTooltip("ReShade values change without a rebuild; built-in effects still rebuild.\nChanging this reloads the active effects.");
        if (ui::resetMark("Instant ReShade sliders", liveReshadeUniforms != VkBasaltSettings{}.liveReshadeUniforms, VkBasaltSettings{}.liveReshadeUniforms ? "on" : "off"))
        {
            settingsManager.setLiveReshadeUniforms(VkBasaltSettings{}.liveReshadeUniforms);
            saveOverlaySettings();
            applyRequested = true;
        }

        ui::panelRow();
        bool enableOnLaunch = settingsManager.getEnableOnLaunch();
        if (ui::toggle("Effects on at launch", &enableOnLaunch))
        {
            settingsManager.setEnableOnLaunch(enableOnLaunch);
            saveOverlaySettings();
        }
        ImGui::SetItemTooltip("Off: effects start off and are turned on with the effects switch");
        if (ui::resetMark("Effects on at launch", enableOnLaunch != VkBasaltSettings{}.enableOnLaunch, VkBasaltSettings{}.enableOnLaunch ? "on" : "off"))
        {
            settingsManager.setEnableOnLaunch(VkBasaltSettings{}.enableOnLaunch);
            saveOverlaySettings();
        }

        ui::panelRow();
        bool       depthCapture  = settingsManager.getDepthCapture();
        const bool safeAntiCheat = settingsManager.getSafeAntiCheat();
        const bool running       = depthCaptureRunning.load(std::memory_order_relaxed);
        ImGui::BeginDisabled(safeAntiCheat);
        if (ui::toggle("Depth capture", &depthCapture))
        {
            settingsManager.setDepthCapture(depthCapture);
            saveOverlaySettings();
        }
        ImGui::EndDisabled();
        if (safeAntiCheat)
            ImGui::SetItemTooltip("%s", depthCaptureStatus(depthCapture, safeAntiCheat, running).c_str());
        else
            ImGui::SetItemTooltip("For effects that read depth; most do not need it. Read when the game starts.\n%s", depthCaptureStatus(depthCapture, safeAntiCheat, running).c_str());
        if (!safeAntiCheat)
            ui::nextLaunchAtRight("Depth capture", depthCapture != running);
        if (ui::resetMark("Depth capture", depthCapture != VkBasaltSettings{}.depthCapture, VkBasaltSettings{}.depthCapture ? "on" : "off"))
        {
            settingsManager.setDepthCapture(VkBasaltSettings{}.depthCapture);
            saveOverlaySettings();
        }
        ui::endPanel();
        ui::endScrollArea();
        ui::footer();
        ui::footerNote("Saved for every game");
    }

}
