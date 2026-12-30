#include "overlay/ui_map.hpp"
#include "imgui_overlay.hpp"
#include "overlay/definition_title.hpp"
#include "overlay/overlay_style.hpp"
#include "overlay/frame_draw.hpp"
#include "overlay/widgets.hpp"
#include "effects/effect_registry.hpp"
#include "settings_manager.hpp"
#include "config_serializer.hpp"
#include "profile_undo.hpp"
#include "params/field_editor.hpp"
#include "input_blocker.hpp"
#include "logger.hpp"
#include "wayland_display.hpp"
#include "util.hpp"
#include "config_value.hpp"
#include "chain_rows.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <optional>

#include "imgui.h"
#include "imgui_internal.h"

namespace vkBasalt
{
    namespace
    {
        bool renderPreprocessorDef(PreprocessorDefinition& def, EffectRegistry* registry, const std::string& effectName, bool& changed,
                                   const std::vector<std::string>* users)
        {
            const bool  added    = def.defaultValue.empty();
            const float gap      = ImGui::GetStyle().ItemSpacing.x;
            const float control  = ui::px(ui::Size::control);
            const bool  switched = definitionIsSwitch(def.name, def.value, def.defaultValue);
            int         whole    = 0;
            const bool  stepped  = !switched && parseWhole(def.value, whole);
            bool        remove   = false;
            std::string detail;
            if (users && users->empty())
                detail = ", no loaded effect reads it";
            else if (users)
            {
                detail = ", used by ";
                for (size_t i = 0; i < users->size() && i < 3; i++)
                    detail += (i ? ", " : "") + (*users)[i];
                if (users->size() > 3)
                    detail += " and " + std::to_string(users->size() - 3) + " more";
            }
            const float textW  = ui::px(120.0f);
            const float valueW = switched ? ui::px(ui::Size::switchWidth) : stepped ? 2.0f * control + ui::px(52.0f) + 2.0f * gap : textW;
            const float atEnd  = valueW + (added ? gap + control : 0.0f);
            ui::panelRow(ui::Size::tallRow);
            ui::twoLineName(definitionTitle(def.name), def.name, detail, atEnd + (added ? 0.0f : ui::resetMarkRoom()));
            ui::alignRight(atEnd);
            if (switched)
            {
                bool on = def.value == "1";
                if (ui::toggle(("##" + def.name).c_str(), &on))
                {
                    registry->setPreprocessorDefValue(effectName, def.name, on ? "1" : "0");
                    changed = true;
                }
            }
            else if (stepped)
            {
                if (ui::intField(def.name.c_str(), &whole, std::numeric_limits<int>::min(), std::numeric_limits<int>::max()))
                {
                    registry->setPreprocessorDefValue(effectName, def.name, std::to_string(whole));
                    changed = true;
                }
            }
            else
            {
                char valueBuf[64];
                strncpy(valueBuf, def.value.c_str(), sizeof(valueBuf) - 1);
                valueBuf[sizeof(valueBuf) - 1] = '\0';
                if (ui::textField(def.name.c_str(), valueBuf, sizeof(valueBuf), "", textW))
                {
                    registry->setPreprocessorDefValue(effectName, def.name, valueBuf);
                    changed = true;
                }
            }
            if (added)
            {
                ImGui::SameLine();
                remove = ui::button(("x##" + def.name).c_str(), ui::Kind::Secondary, control);
                ImGui::SetItemTooltip("Remove this definition");
            }
            else if (ui::resetMark(def.name.c_str(), def.value != def.defaultValue, def.defaultValue))
            {
                registry->setPreprocessorDefValue(effectName, def.name, def.defaultValue);
                changed = true;
            }
            return remove;
        }

        bool renderGlobalDefinitions(EffectRegistry* registry, GlobalDefinitionDraft& draft)
        {
            const OverlayPalette&               palette = activePalette();
            std::vector<PreprocessorDefinition> globals;
            std::vector<std::vector<std::string>> users;
            for (const PreprocessorDefinition& global : registry->getGlobalDefinitions())
            {
                std::vector<std::string> readers = registry->globalDefinitionUsers(global.name);
                if (!global.defaultValue.empty() && readers.empty())
                    continue;
                globals.push_back(global);
                users.push_back(std::move(readers));
            }
            const std::string count = std::to_string(globals.size());
            if (!ui::disclosure("globaldefinitions", "Definitions for every effect", palette.text, ImGui::GetContentRegionAvail().x, count.c_str()))
                return false;

            bool changed = false;
            std::optional<std::string> removal;
            ui::beginPanel();
            for (size_t i = 0; i < globals.size(); i++)
            {
                ImGui::PushID(static_cast<int>(i));
                if (renderPreprocessorDef(globals[i], registry, "", changed, &users[i]))
                    removal = globals[i].name;
                ImGui::PopID();
            }
            ui::panelRow(ui::Size::tallRow);
            const float gap      = ImGui::GetStyle().ItemSpacing.x;
            const float addWidth = ui::buttonWidth("Add##globaldefinition");
            const float valueW   = ui::px(52.0f) + 2.0f * ui::px(ui::Size::control) + gap - addWidth;
            if (ui::textField("##globalname", draft.name, sizeof(draft.name), "New definition", ImGui::GetContentRegionAvail().x - valueW - addWidth - 2.0f * gap))
                draft.error.clear();
            ImGui::SameLine();
            if (ui::textField("##globalvalue", draft.value, sizeof(draft.value), "Value", valueW))
                draft.error.clear();
            ImGui::SameLine();
            const bool add = ui::button("Add##globaldefinition", ui::Kind::Secondary, addWidth);
            ui::endPanel();
            if (removal)
            {
                registry->removeGlobalDefinition(*removal);
                changed = true;
            }
            if (add)
            {
                draft.error = registry->addGlobalDefinition(draft.name, draft.value);
                if (!draft.error.empty())
                    Logger::info("global definition refused: " + draft.error);
                if (draft.error.empty())
                {
                    draft.name[0]  = '\0';
                    draft.value[0] = '\0';
                    changed        = true;
                }
            }
            if (!draft.error.empty())
                ui::errorText(draft.error.c_str());
            ImGui::TreePop();
            return changed;
        }

    }

    void ImGuiOverlay::renderGlobalDefinitionsView()
    {
        if (pEffectRegistry)
            if (renderGlobalDefinitions(pEffectRegistry, globalDefinitionDraft))
                markDefinitionChanged();
    }

    void ImGuiOverlay::renderEffectRows(const std::string& effectName)
    {
        const OverlayPalette&           palette = activePalette();
        const std::vector<EffectParam*> params  = pEffectRegistry->getParametersForEffect(effectName);
        std::string category;
        bool        categoryOpen = true;
        bool        anyShown     = false;
        std::string active;
        std::string hovered;
        for (size_t i = 0; i < params.size(); i++)
        {
            if (params[i]->hidden)
                continue;
            if (params[i]->category != category)
            {
                category     = params[i]->category;
                categoryOpen = true;
                if (!category.empty())
                {
                    size_t rows = 0;
                    for (size_t j = i; j < params.size() && params[j]->category == category; j++)
                        rows += params[j]->hidden ? 0 : 1;
                    ImGui::PushID(static_cast<int>(i + 2000));
                    ui::panelRow(ui::Size::control);
                    ImGui::PushFont(ui::fonts().bold, FontSize::label);
                    categoryOpen = ui::disclosure("category", category.c_str(), palette.muted, ImGui::GetContentRegionAvail().x, std::to_string(rows).c_str(), !params[i]->categoryClosed);
                    ImGui::PopFont();
                    if (categoryOpen)
                        ImGui::TreePop();
                    ImGui::PopID();
                }
            }
            anyShown = true;
            if (!categoryOpen)
                continue;
            ImGui::PushID(static_cast<int>(i));
            FieldInteraction interaction;
            if (renderFieldEditor(*params[i], interaction))
                markEffectValuesChanged(effectName);
            if (interaction.active)
                active = params[i]->name;
            if (interaction.hovered)
                hovered = params[i]->name;
            ImGui::PopID();
        }
        pEffectRegistry->setEditedParameter(effectName, active, hovered);

        const bool                           halfShown = pEffectRegistry->effectUsesMinPrecision(effectName);
        std::vector<PreprocessorDefinition>& defs      = pEffectRegistry->getPreprocessorDefs(effectName);
        if (!halfShown && defs.empty())
        {
            if (!anyShown)
            {
                ui::panelRow();
                ImGui::AlignTextToFramePadding();
                ImGui::TextColored(palette.muted, "No parameters");
            }
            return;
        }

        ui::panelRow(ui::Size::control);
        ImGui::AlignTextToFramePadding();
        ui::sectionLabel("This effect");
        if (halfShown)
        {
            ui::panelRow();
            bool half = pEffectRegistry->getAllowHalfPrecision(effectName);
            ImGui::BeginGroup();
            const bool flipped = ui::parameterSwitch("Half precision", &half);
            ImGui::EndGroup();
            ImGui::SetItemTooltip("16-bit math: faster, but it can band or flicker. Applies at the next rebuild.");
            const bool reset = ui::resetMark("Half precision", half, "off");
            if (flipped || reset)
            {
                pEffectRegistry->setAllowHalfPrecision(effectName, half && !reset);
                markEdited();
            }
        }
        if (defs.empty())
            return;

        ui::panelRow();
        if (!ui::disclosure("preprocessor", "Definitions", palette.text, ImGui::GetContentRegionAvail().x, std::to_string(defs.size()).c_str()))
            return;
        for (size_t i = 0; i < defs.size(); i++)
        {
            ImGui::PushID(static_cast<int>(i + 1000));
            if (pEffectRegistry->isSetGlobally(defs[i].name))
            {
                const Badge global{Tone::Muted, std::nullopt, "set for every effect"};
                ui::panelRow(ui::Size::tallRow);
                ui::twoLineName(definitionTitle(defs[i].name), defs[i].name, "", ui::badgeWidth(global, true));
                ui::alignRight(ui::badgeWidth(global, true));
                ui::badge(global, nullptr, true);
            }
            else
            {
                bool changed = false;
                renderPreprocessorDef(defs[i], pEffectRegistry, effectName, changed, nullptr);
                if (changed)
                    markDefinitionChanged();
            }
            ImGui::PopID();
        }
        ImGui::TreePop();
    }

    std::vector<OverlayWarning> ImGuiOverlay::overlayWarnings() const
    {
        std::vector<OverlayWarning> warnings;
        if (conflictingLayerLoaded())
            warnings.push_back({"Upstream vkBasalt runs too", "Upstream vkBasalt runs in this game too, from " + conflictingLayerPath()
                                                                 + ", so effects can apply twice: leave ENABLE_VKBASALT out of its launch options."});
        if (saveFailed)
            warnings.push_back({"Profile not saved", "Profile not saved: changes run now and are lost at next launch."});
        if (settingsSaveFailed)
            warnings.push_back({"Settings not saved", "Settings not saved: changes run now and are lost at next launch."});
        if (shaderMgrSaveFailed)
            warnings.push_back({"Shader folders not saved", "Shader folders not saved: changes run now and are lost at next launch."});
        if (!isInputBlocked())
            warnings.push_back({"The game still gets your input",
                                isWayland() ? "The game still gets your input: start it with vkdaedalus-run (in Steam: vkdaedalus-run %command%)."
                                            : "The game still gets your input: the overlay could not grab the keyboard and pointer. Started with vkdaedalus-run, it would hold them with no grab."});
        return warnings;
    }

    void ImGuiOverlay::renderWarnings(const FrameLayout& layout, const std::vector<OverlayWarning>& warnings, const OverlayPalette& palette)
    {
        if (warnings.empty())
            return;
        const LayoutRect& rect = layout.warnings;
        ImDrawList*       list = ImGui::GetWindowDrawList();
        const float       s    = layout.scale;
        const float       size = FontSize::small * s;
        const float       icon = 16.0f * s;
        const float       pad  = ui::Size::cardPadX * s;
        const float       lineH = rect.h / static_cast<float>(warnings.size());
        const ImU32       ink  = ImGui::GetColorU32(palette.warn);
        list->AddRectFilled(topLeft(rect), bottomRight(rect), ImGui::GetColorU32(ui::mix(palette.panel, palette.warn, 0.12f)));
        for (size_t i = 0; i < warnings.size(); i++)
        {
            const float y = rect.y + static_cast<float>(i) * lineH;
            drawIcon(list, Icon::Warning, ImVec2(rect.x + pad, y + (lineH - icon) * 0.5f), icon, ink);
            list->AddText(fonts.body, size, ImVec2(rect.x + pad + icon + ui::Size::gap * s, y + (lineH - size) * 0.5f), ink, warnings[i].words.c_str());
            Logger::trace("overlay warning: " + warnings[i].detail);
        }
        ImGui::SetCursorScreenPos(topLeft(rect));
        ImGui::InvisibleButton("##warnings", ImVec2(rect.w, rect.h));
        if (ImGui::BeginItemTooltip())
        {
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
            for (const OverlayWarning& warning : warnings)
                ImGui::TextUnformatted(warning.detail.c_str());
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
    }

    void ImGuiOverlay::renderEffectsHeading()
    {
        const OverlayPalette& palette = activePalette();
        const float           caption = FontSize::caption * ui::px(1.0f);
        const std::string     key     = settingsManager.getToggleKey();
        ui::heading("Effects");
        if (ui::switchAtRight("Effects###effectsswitch", state.effectsEnabled).clicked)
            toggleEffectsRequested = true;
        ImGui::SetItemTooltip("Every effect on or off (%s)", key.c_str());
        const ImVec2 cap = keyCapSize(fonts.body, caption, key.c_str());
        const ImVec2 min = ImGui::GetItemRectMin();
        const ImVec2 max = ImGui::GetItemRectMax();
        drawKeyCap(ImGui::GetWindowDrawList(), fonts.body, caption, ImVec2(min.x - ui::px(12.0f) - cap.x, min.y + (max.y - min.y - cap.y) * 0.5f), key.c_str(), palette);
    }

    void ImGuiOverlay::renderSafeAntiCheat()
    {
        const OverlayPalette&            palette   = activePalette();
        bool                             safe      = settingsManager.getSafeAntiCheat();
        const std::string&               lock      = settingsManager.getSafeAntiCheatLock();
        const bool                       noProfile = activeGameName.empty();
        const bool                       changes   = lock.empty() && !noProfile;
        const std::optional<std::string> fixed     = fixedConfigFile();
        ui::beginPanel();
        ui::panelRow();
        ImGui::BeginDisabled(!changes);
        const bool clicked = ui::toggle("Safe Anti-Cheat", &safe);
        ImGui::EndDisabled();
        if (!lock.empty())
            ImGui::SetItemTooltip("Locked on: this game ships %s.", lock.c_str());
        else if (noProfile)
            ImGui::SetItemTooltip("This program's name could not be read, so there is no file to keep the choice in.");
        else if (fixed)
            ImGui::SetItemTooltip("Running %s from VKDAEDALUS_CONFIG_FILE: a change here runs now and is not kept, since that file decides at every launch.",
                                  fixed->c_str());
        else if (ImGui::BeginItemTooltip())
        {
            ImGui::Text("Effects cannot read depth, so none can see through walls.");
            ImGui::Text("Effects that need depth are marked and blocked.");
            ImGui::TextColored(palette.warn, "vkDaedalus is still visible to anti-cheat software.");
            ImGui::EndTooltip();
        }
        if (!lock.empty())
        {
            const float icon = ui::px(16.0f);
            drawIcon(ImGui::GetWindowDrawList(), Icon::Lock,
                     ImVec2(ui::switchLeft() - ui::px(ui::Size::gap) - icon, ImGui::GetItemRectMin().y + (ImGui::GetItemRectSize().y - icon) * 0.5f), icon,
                     ImGui::GetColorU32(palette.muted));
        }
        if (clicked)
        {
            settingsManager.setSafeAntiCheat(safe);
            if (!fixed)
                ConfigSerializer::saveGameSettings(activeGameName, {settingsManager.getSafeAntiCheat()});
            applyRequested = true;
            lastChangeTime = std::chrono::steady_clock::now();
        }
        ui::endPanel();
    }

    void ImGuiOverlay::refreshProfileList()
    {
        if (!profileListStale)
            return;
        profileList      = ConfigSerializer::listProfiles();
        profileGames     = ConfigSerializer::profileUsers();
        profileListStale = false;
    }

    void ImGuiOverlay::renderProfilePicker(const LayoutRect& rect, const OverlayPalette& palette)
    {
        ImDrawList* list     = ImGui::GetWindowDrawList();
        const auto  drawName = [&](const std::string& name, bool open) {
            const float  s       = rect.h / ui::Size::control;
            const float  size    = FontSize::body * s;
            const float  chevron = 14.0f * s;
            ui::textWithin(ImVec2(rect.x + 12.0f * s, rect.y + (rect.h - size) * 0.5f), rect.right() - chevron - 16.0f * s, name, palette.text, FontSize::body);
            ui::drawChevron(list, ImVec2(rect.right() - 10.0f * s - chevron * 0.5f, rect.y + rect.h * 0.5f), chevron, open ? 3.0f : 1.0f, ImGui::GetColorU32(palette.muted));
        };

        if (activeGameName.empty() || activeProfileName.empty())
        {
            ui::pressable("Profile###profiletile", rect, ui::Kind::Secondary, false);
            const std::optional<std::string> fixed = fixedConfigFile();
            if (activeGameName.empty())
                ImGui::SetItemTooltip("This program's name could not be read, so it has no profiles.");
            else
                ImGui::SetItemTooltip("Running %s from VKDAEDALUS_CONFIG_FILE: changes here run now and are not saved.", fixed ? fixed->c_str() : "a fixed config file");
            drawName(activeGameName.empty() ? "No profile" : (fixed ? std::filesystem::path(*fixed).filename().string() : std::string("Fixed file")), false);
            return;
        }

        refreshProfileList();
        const auto gamesOf = [&](const std::string& profile) {
            const auto found = profileGames.find(profile);
            return found == profileGames.end() ? std::vector<std::string>{} : found->second;
        };
        const auto switchTo = [&](const std::string& profile, const std::string& renamedFrom) {
            activeProfileName = profile;
            activeProfilePath = profile == DEFAULT_PROFILE_NAME ? ConfigSerializer::ensureDefaultProfile() : ConfigSerializer::getProfilePath(profile);
            pendingConfigPath = activeProfilePath;
            applyRequested    = true;
            profileListStale  = true;
            frameGenerationAssignmentsChanged(renamedFrom);
        };
        if (std::exchange(comeBackSwitchPending, false))
            switchTo(comeBackProfile, "");

        bool            openOffProfile    = false;
        bool            openNewProfile    = false;
        bool            openRenameProfile = false;
        bool            openDeleteProfile = false;
        const TileState opener            = ui::pressable("##profile", rect, ui::Kind::Secondary);
        if (ImGui::IsItemActivated())
            profileMenuClosedByPress = profileMenuWasOpen;
        if (opener.clicked && !profileMenuClosedByPress)
            ImGui::OpenPopup("ProfileMenu");
        if (!profileMenuWasOpen)
            ImGui::SetItemTooltip("The profile %s runs", activeGameName.c_str());
        ImGui::SetNextWindowPos(ImVec2(rect.x, rect.bottom() + ui::px(4.0f)), ImGuiCond_Appearing);
        ImGui::SetNextWindowSizeConstraints(ImVec2(rect.w, 0.0f), ImVec2(FLT_MAX, FLT_MAX));
        const bool menuOpen = ui::beginPopup("ProfileMenu");
        drawName(activeProfileName, menuOpen);
        if (menuOpen)
        {
            for (size_t p = 0; p < profileList.size(); p++)
            {
                const std::string& profile  = profileList[p];
                const bool         selected = profile == activeProfileName;
                if (profile == BYPASS_PROFILE_NAME && p > 0)
                    ui::menuSeparator();
                const size_t      users = gamesOf(profile).size();
                const std::string shown = profile == BYPASS_PROFILE_NAME
                                            ? profile + " (vkDaedalus off)"
                                            : profile + " (" + std::to_string(users) + (users == 1 ? " game)" : " games)") + "###profile " + profile;
                if (ui::option(shown.c_str(), selected) && !selected)
                {
                    if (profileDirty)
                        autoSaveProfile();
                    paramsDirty = false;
                    if (profile == BYPASS_PROFILE_NAME)
                        openOffProfile = true;
                    else
                    {
                        ConfigSerializer::setActiveProfile(activeGameName, profile);
                        switchTo(profile, "");
                    }
                }
                if (profile == BYPASS_PROFILE_NAME)
                    ImGui::SetItemTooltip("Asks first. Stops the effects and the frame copy now, and from the next launch nothing of vkDaedalus loads in this game");
                if (profile != BYPASS_PROFILE_NAME && users > 0)
                {
                    std::string list;
                    for (const std::string& game : gamesOf(profile))
                        list += (list.empty() ? "" : ", ") + game;
                    ImGui::SetItemTooltip("Used by %s", list.c_str());
                }
                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ui::menuSeparator();
            if (ui::option("New...##newprofile", false))
                openNewProfile = true;
            const bool fixedProfile = activeProfileName == DEFAULT_PROFILE_NAME || activeProfileName == BYPASS_PROFILE_NAME;
            const char* keptWhy     = activeProfileName == DEFAULT_PROFILE_NAME ? "default is kept: every game without a profile of its own uses it"
                                                                                : "none is kept: it turns vkDaedalus off for a game";
            if (ui::option(("Rename " + activeProfileName + "...##renameprofile").c_str(), false, !fixedProfile))
                openRenameProfile = true;
            if (fixedProfile)
                ImGui::SetItemTooltip("%s", keptWhy);
            if (ui::option(("Delete " + activeProfileName + "...##delprofile").c_str(), false, !fixedProfile))
                openDeleteProfile = true;
            if (fixedProfile)
                ImGui::SetItemTooltip("%s", keptWhy);
            ui::endPopup();
        }
        profileMenuWasOpen = menuOpen;
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
            profileMenuClosedByPress = false;
        if (activeProfileName == BYPASS_PROFILE_NAME)
            ImGui::SetItemTooltip("vkDaedalus off from the next launch");

        const ImVec2 anchor(rect.x, rect.bottom() + ui::px(4.0f));
        const float  dialogWidth = ui::px(340.0f);
        const auto   buttonRow   = [&](const char* cancelLabel, const char* primaryLabel, ui::Kind kind, bool enabled, const char* why) {
            const float gap      = ImGui::GetStyle().ItemSpacing.x;
            const float cancelW  = ui::buttonWidth(cancelLabel);
            const float primaryW = ui::buttonWidth(primaryLabel, kind);
            ui::rightAlign(cancelW + gap + primaryW);
            const bool cancelled = ui::button(cancelLabel);
            ImGui::SameLine();
            ImGui::BeginDisabled(!enabled);
            const bool confirmed = ui::button(primaryLabel, kind);
            ImGui::EndDisabled();
            if (!enabled && why != nullptr)
                ImGui::SetItemTooltip("%s", why);
            return std::make_pair(cancelled, confirmed);
        };
        if (openOffProfile)
            ImGui::OpenPopup("OffProfilePopup");
        if (openNewProfile)
            ImGui::OpenPopup("NewProfilePopup");
        if (openRenameProfile)
            ImGui::OpenPopup("RenameProfilePopup");
        if (openDeleteProfile)
            ImGui::OpenPopup("DeleteProfilePopup");

        ImGui::SetNextWindowPos(anchor, ImGuiCond_Appearing);
        ImGui::SetNextWindowSize(ImVec2(dialogWidth, 0.0f));
        if (ui::beginPopup("OffProfilePopup"))
        {
            ui::popupTitle(("Turn vkDaedalus off for " + activeGameName + "?").c_str());
            ui::note(("The effects stop now, and from the next launch nothing of vkDaedalus loads in " + activeGameName + ". Until the game closes, " +
                      settingsManager.getOverlayKey() + " brings it back.")
                         .c_str());
            ui::note("Afterwards, in Steam's launch options:");
            ui::note("vkdaedalus-run --profile default %command%");
            ui::note("or in a terminal:");
            ui::note(("vkdaedalus-profile " + activeGameName + " default").c_str());
            const auto [cancelled, confirmed] = buttonRow("Cancel##offprofile", "Turn off", ui::Kind::Danger, true, nullptr);
            if (confirmed)
            {
                if (ConfigSerializer::setActiveProfile(activeGameName, BYPASS_PROFILE_NAME))
                {
                    profileBeforeOff = activeProfileName;
                    activeProfileName = BYPASS_PROFILE_NAME;
                    activeProfilePath.clear();
                    profileListStale       = true;
                    offInThisRunRequested  = true;
                    frameGenerationAssignmentsChanged("");
                }
                else
                    Logger::warn("configs/.active_profiles could not be written, so " + activeGameName + " keeps " + activeProfileName);
                ImGui::CloseCurrentPopup();
            }
            if (cancelled)
                ImGui::CloseCurrentPopup();
            ui::endPopup();
        }

        ImGui::SetNextWindowPos(anchor, ImGuiCond_Appearing);
        ImGui::SetNextWindowSize(ImVec2(dialogWidth, 0.0f));
        if (ui::beginPopup("NewProfilePopup"))
        {
            static char        newProfileName[64] = "";
            static std::string newProfileProblem;
            ui::popupTitle("New profile");
            ui::note(("A copy of " + activeProfileName + "; this game switches to it.").c_str());
            if (ui::textField("##newprofname", newProfileName, sizeof(newProfileName), "name", ImGui::GetContentRegionAvail().x))
                newProfileProblem.clear();
            if (!newProfileProblem.empty())
                ui::errorText(newProfileProblem.c_str());
            const auto [cancelled, create] = buttonRow("Cancel##newprofile", "Create", ui::Kind::Primary, newProfileName[0] != '\0', "Type a name first");
            if (create)
            {
                if (profileDirty)
                    autoSaveProfile();
                const std::string wanted = newProfileName;
                newProfileProblem        = ConfigSerializer::createProfile(wanted, activeProfileName);
                if (newProfileProblem.empty() && !ConfigSerializer::setActiveProfile(activeGameName, wanted))
                    newProfileProblem = "made, but configs/.active_profiles could not be written, so this game keeps " + activeProfileName;
                if (newProfileProblem.empty())
                {
                    switchTo(wanted, "");
                    newProfileName[0] = '\0';
                    ImGui::CloseCurrentPopup();
                }
                else
                    Logger::info("new profile refused: " + newProfileProblem);
            }
            if (cancelled)
            {
                newProfileProblem.clear();
                ImGui::CloseCurrentPopup();
            }
            ui::endPopup();
        }

        ImGui::SetNextWindowPos(anchor, ImGuiCond_Appearing);
        ImGui::SetNextWindowSize(ImVec2(dialogWidth, 0.0f));
        if (ui::beginPopup("RenameProfilePopup"))
        {
            static char        renamedTo[64] = "";
            static std::string renameProblem;
            if (ImGui::IsWindowAppearing())
            {
                std::snprintf(renamedTo, sizeof(renamedTo), "%s", activeProfileName.c_str());
                renameProblem.clear();
            }
            const size_t users = gamesOf(activeProfileName).size();
            ui::popupTitle(("Rename " + activeProfileName).c_str());
            ui::note((std::to_string(users) + (users == 1 ? " game keeps it" : " games keep it")).c_str());
            if (ui::textField("##renameprofile", renamedTo, sizeof(renamedTo), "new name", ImGui::GetContentRegionAvail().x))
                renameProblem.clear();
            if (!renameProblem.empty())
                ui::errorText(renameProblem.c_str());
            const bool changedName          = renamedTo[0] != '\0' && activeProfileName != renamedTo;
            const auto [cancelled, renamed] = buttonRow("Cancel##renameprofile", "Rename", ui::Kind::Primary, changedName, "Type another name first");
            if (renamed)
            {
                if (profileDirty)
                    autoSaveProfile();
                const std::string wanted  = renamedTo;
                const std::string renamed = activeProfileName;
                renameProblem             = ConfigSerializer::renameProfile(renamed, wanted);
                if (renameProblem.empty())
                {
                    switchTo(wanted, renamed);
                    ImGui::CloseCurrentPopup();
                }
                else
                    Logger::info("rename refused: " + renameProblem);
            }
            if (cancelled)
                ImGui::CloseCurrentPopup();
            ui::endPopup();
        }

        ImGui::SetNextWindowPos(anchor, ImGuiCond_Appearing);
        ImGui::SetNextWindowSize(ImVec2(dialogWidth, 0.0f));
        if (ui::beginPopup("DeleteProfilePopup"))
        {
            static std::string deleteProblem;
            if (ImGui::IsWindowAppearing())
                deleteProblem.clear();
            const std::vector<std::string> users = gamesOf(activeProfileName);
            std::string                    goBack;
            for (const std::string& game : users)
                goBack += (goBack.empty() ? "" : ", ") + game;
            ui::popupTitle(("Delete profile " + activeProfileName + "?").c_str());
            ui::note(((goBack.empty() ? activeGameName : goBack) + (users.size() > 1 ? " go" : " goes") + " back to default; its file is deleted").c_str());
            if (!deleteProblem.empty())
                ui::errorText(deleteProblem.c_str());
            const auto [cancelled, confirmed] = buttonRow("Cancel", "Yes, delete", ui::Kind::Danger, true, nullptr);
            if (confirmed)
            {
                deleteProblem = ConfigSerializer::deleteProfile(activeProfileName);
                if (deleteProblem.empty())
                {
                    profileDirty = false;
                    paramsDirty  = false;
                    switchTo(DEFAULT_PROFILE_NAME, "");
                    ImGui::CloseCurrentPopup();
                }
                else
                    Logger::info("delete refused: " + deleteProblem);
            }
            if (cancelled)
                ImGui::CloseCurrentPopup();
            ui::endPopup();
        }
    }

    void ImGuiOverlay::renderMainView(const KeyboardState& keyboard)
    {
        if (!pEffectRegistry)
            return;

        std::vector<std::string> selectedEffects = pEffectRegistry->getSelectedEffects();
        const OverlayPalette&    palette         = activePalette();
        const ImGuiStyle&        style           = ImGui::GetStyle();

        renderEffectsHeading();
        renderSafeAntiCheat();
        ImGui::AlignTextToFramePadding();
        ui::sectionLabel("Chain");
        ImGui::SetItemTooltip("The effects the game's picture passes through, from the first to the last");
        if (!rowKeyProblem.empty())
        {
            ImGui::SameLine();
            ui::badge({Tone::Warn, Icon::Warning, rowKeyProblem});
        }
        ui::alignRight(ui::buttonWidth("Add effects..."));
        if (ui::button("Add effects..."))
        {
            inSelectionMode = true;
            insertPosition.reset();
            pendingAddEffects.clear();
        }

        const std::vector<std::string> compiling = effectCompileJobs.compiling();
        if (compiling.empty())
            compilingSince.reset();
        else if (!compilingSince)
            compilingSince = std::chrono::steady_clock::now();
        if (compilingSince && std::chrono::steady_clock::now() - *compilingSince >= std::chrono::seconds(1))
        {
            std::string names;
            for (const std::string& name : compiling)
                names += (names.empty() ? "" : "\n") + name;
            const std::string count = std::to_string(compiling.size()) + (compiling.size() == 1 ? " effect" : " effects");
            ui::badge(Badge{Tone::Warn, Icon::Restart, "Compiling " + count}, names.c_str(), false, "Compiling");
            ImGui::SameLine();
            if (ui::lineButton("Cancel##compiling"))
                effectCompileJobs.cancel();
            ImGui::SetItemTooltip("Stops the effects still compiling. The one compiling now finishes\nand stays in compiled effects; the rest never start.");
        }
        bindRowKey(keyboard);

        ui::beginScrollArea("EffectList");

        dragTargetIndex.reset();
        std::optional<size_t>                    removeIndex;
        std::optional<std::pair<size_t, size_t>> moveIndex;

        std::vector<uint32_t> ownGpus;
        for (const std::string& name : selectedEffects)
            ownGpus.push_back(pEffectRegistry ? pEffectRegistry->getEffectGpu(name) : 0);
        const std::vector<uint32_t> rowGpus     = effectiveGpus(ownGpus);
        const bool                  crossing    = std::any_of(rowGpus.begin(), rowGpus.end(), [](uint32_t gpu) { return gpu != gameGpu; });
        const bool                  severalGpus = state.gpus.size() > 1;

        const float rowH   = ui::px(ui::Size::row);
        const float lineH  = ui::px(ui::Size::control);
        const float inRowH = ui::px(ui::Size::inRow);
        const float gap    = ui::px(ui::Size::gap);

        if (selectedEffects.empty())
            ui::note("No effects yet");

        std::vector<std::vector<TechniqueInfo>> rowTechniques;
        for (const std::string& name : selectedEffects)
            rowTechniques.push_back(pEffectRegistry->techniquesOf(name));
        const std::vector<bool> drawn = rowsDrawn(selectedEffects, rowTechniques);

        for (size_t i = 0; i < selectedEffects.size(); i++)
        {
            if (!drawn[i])
                continue;
            const std::string&   effectName = selectedEffects[i];
            const TechniqueInfo* technique  = techniqueOfRowIn(effectName, rowTechniques[i]);
            const std::string    rowKey     = pEffectRegistry->getEffectKey(effectName);
            ImGui::PushID(effectName.c_str());

            const ImVec2  rowMin   = ImGui::GetCursorScreenPos();
            const float   rowWidth = ImGui::GetContentRegionAvail().x;
            const ImVec2  rowMax(rowMin.x + rowWidth, rowMin.y + rowH);
            const ImVec2  fillMin(rowMin.x - gap, rowMin.y);
            const ImVec2  fillMax(rowMax.x + gap, rowMax.y);
            const bool    rowHovered = ImGui::IsMouseHoveringRect(fillMin, fillMax) && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
            const ImVec4& rowFill    = palette.control;
            ImDrawList*   list       = ImGui::GetWindowDrawList();
            list->AddRectFilled(fillMin, fillMax, ImGui::GetColorU32(ImVec4(rowFill.x, rowFill.y, rowFill.z, 0.7f * ui::eased(ImGui::GetID("row"), "hover", rowHovered))),
                                ui::px(ui::Size::radius));
            list->AddLine(rowMin, ImVec2(rowMax.x, rowMin.y), ImGui::GetColorU32(palette.hairline), 1.0f);
            if (isDragging && dragSourceIndex != i && rowHovered)
            {
                dragTargetIndex = i;
                list->AddRect(fillMin, fillMax, ImGui::GetColorU32(palette.accent), ui::px(ui::Size::radius), 1.0f);
            }

            const bool           effectFailed = pEffectRegistry ? pEffectRegistry->hasEffectFailed(effectName) : false;
            const EffectOnDevice onDevice     = pEffectRegistry ? pEffectRegistry->getEffectOnDevice(effectName, pLogicalDevice) : EffectOnDevice{};
            const std::string    leftOut      = onDevice.readsDepth && !settingsManager.getSafeAntiCheat() ? "" : onDevice.leftOut;
            std::string          notes;
            for (const std::string& notice : onDevice.notices)
                notes += (notes.empty() ? "" : "\n") + notice;
            const std::string effectError = effectFailed && pEffectRegistry ? pEffectRegistry->getEffectError(effectName) : "";

            const float lineY = rowMin.y + (rowH - lineH) * 0.5f;
            ImGui::SetCursorScreenPos(ImVec2(rowMin.x, lineY));
            bool effectEnabled = pEffectRegistry ? pEffectRegistry->isEffectEnabled(effectName) : true;
            if (ui::checkbox("##enabled", &effectEnabled))
            {
                if (pEffectRegistry)
                    pEffectRegistry->setEffectEnabled(effectName, effectEnabled);
                markEdited();
            }

            const auto  timing          = state.effectGpuMilliseconds.find(effectName);
            const float dotsWidth       = inRowH;
            const float dotsX           = rowMax.x - dotsWidth;
            char        timingLabel[32] = "";
            if (timing != state.effectGpuMilliseconds.end())
                std::snprintf(timingLabel, sizeof(timingLabel), "%.2f ms", timing->second);
            ImGui::PushFont(nullptr, FontSize::small);
            const float timingWidth = timingLabel[0] ? ImGui::CalcTextSize("88.88 ms").x : 0.0f;
            const float timingText  = timingLabel[0] ? ImGui::CalcTextSize(timingLabel).x : 0.0f;
            ImGui::PopFont();
            const float timingX = dotsX - gap - timingWidth;
            const bool  showGpu = severalGpus && crossing;
            char        gpuTag[16];
            std::snprintf(gpuTag, sizeof(gpuTag), "GPU %u", rowGpus[i]);
            const bool  stray      = showGpu && rowGpus[i] == gameGpu && i > 0 && i + 1 < rowGpus.size() && rowGpus[i - 1] == rowGpus[i + 1] && rowGpus[i - 1] != gameGpu;
            const float pillWidth  = showGpu ? ImGui::CalcTextSize(gpuTag).x + ui::px(20.0f) + (stray ? ui::px(12.0f) : 0.0f) : 0.0f;
            const float pillX      = (timingLabel[0] ? timingX : dotsX) - gap - pillWidth;
            const float rightStart = showGpu ? pillX : (timingLabel[0] ? timingX : dotsX);
            const std::string authorNote = pEffectRegistry ? pEffectRegistry->authorText(effectName) : "";
            const float       infoX      = rightStart - gap - inRowH;
            const float       nameEnd    = authorNote.empty() ? rightStart : infoX;

            const bool        refusedHere = !onDevice.gpuRefusal.empty() && rowGpus[i] != gameGpu;
            const bool        marked      = effectFailed || !leftOut.empty() || !notes.empty() || refusedHere;
            const ImVec4      ink         = !marked ? palette.text : effectFailed ? palette.bad : palette.warn;
            const std::string onGpu       = onDevice.gpu > gameGpu ? "GPU " + std::to_string(onDevice.gpu) : "this GPU";
            const std::string mark        = effectFailed      ? "failed"
                                          : !leftOut.empty() ? (onDevice.readsDepth ? "blocked by Safe Anti-Cheat" : onDevice.becauseOfSwapchain ? "left out on this swapchain" : "left out on " + onGpu)
                                          : !notes.empty()   ? "runs differently on " + onGpu
                                          : refusedHere      ? "on GPU 1"
                                                             : "";
            const std::string shown       = rowLabelOf(effectName, rowTechniques[i]) + (rowKey.empty() ? "" : " [" + rowKey + "]");
            ImGui::SameLine(0.0f, gap);
            if (marked)
                ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, rowMin.y));
            const bool treeOpen = ui::disclosure("effect", shown.c_str(), ink, nameEnd - gap - ImGui::GetCursorScreenPos().x, nullptr, false, marked ? mark.c_str() : nullptr);
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
                ImGui::OpenPopup("effect_context");
            if (effectFailed)
                ImGui::SetItemTooltip("%s", effectError.c_str());
            else if (!leftOut.empty() || !notes.empty())
                ImGui::SetItemTooltip("%s", leftOut.empty() ? notes.c_str() : leftOut.c_str());
            else if (refusedHere)
                ImGui::SetItemTooltip("Planned for GPU %u, runs on GPU 1: %s", rowGpus[i], onDevice.gpuRefusal.c_str());
            else if (technique != nullptr && !technique->tooltip.empty())
                ImGui::SetItemTooltip("%s", technique->tooltip.c_str());
            if (ImGui::IsItemActive() && ImGui::IsMouseDragging(0) && !isDragging)
            {
                isDragging      = true;
                dragSourceIndex = i;
            }

            const float inRowY = rowMin.y + (rowH - inRowH) * 0.5f;
            if (!authorNote.empty())
            {
                ImGui::SetCursorScreenPos(ImVec2(infoX, inRowY));
                const std::string infoName = effectName + " info";
                ImGui::InvisibleButton(infoName.c_str(), ImVec2(inRowH, inRowH));
                const bool   infoHovered = ImGui::IsItemHovered();
                const ImVec2 centre((ImGui::GetItemRectMin().x + ImGui::GetItemRectMax().x) * 0.5f, (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);
                ImGui::GetWindowDrawList()->AddCircle(centre, inRowH * 0.38f, ImGui::GetColorU32(infoHovered ? palette.accent : palette.edge), 0, 1.0f);
                ImGui::PushFont(nullptr, FontSize::caption);
                const ImVec2 glyph = ImGui::CalcTextSize("i");
                ImGui::GetWindowDrawList()->AddText(ImVec2(centre.x - glyph.x * 0.5f, centre.y - glyph.y * 0.5f), ImGui::GetColorU32(palette.secondary), "i");
                ImGui::PopFont();
                if (ImGui::BeginItemTooltip())
                {
                    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
                    ui::popupTitle(("About " + effectName + ", from its author").c_str());
                    ImGui::TextUnformatted(authorNote.c_str());
                    ImGui::PopTextWrapPos();
                    ImGui::EndTooltip();
                }
            }
            if (showGpu)
            {
                ImGui::SetCursorScreenPos(ImVec2(pillX, inRowY));
                const ImVec4 strayBorder = palette.warn;
                if (ui::rowButton((std::string(gpuTag) + "##gpu").c_str(), pillWidth, stray ? &strayBorder : nullptr))
                    ImGui::OpenPopup("gpu_picker");
                const ImVec2 pillBottom(ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y + ui::px(4.0f));
                if (stray)
                {
                    ui::itemDot(Tone::Warn);
                    ImGui::SetItemTooltip("Between two GPU %u effects, so the frame goes to GPU %u and back twice", rowGpus[i - 1], rowGpus[i - 1]);
                }
                else if (ownGpus[i] != 0)
                    ImGui::SetItemTooltip("This effect is set to run on GPU %u.", rowGpus[i]);
                else if (i == 0)
                    ImGui::SetItemTooltip("Runs on GPU 1, the game's GPU.");
                else
                    ImGui::SetItemTooltip("Runs where the effect above it runs, on GPU %u.", rowGpus[i]);
                ImGui::SetNextWindowPos(pillBottom, ImGuiCond_Appearing);
                if (ui::beginPopup("gpu_picker"))
                {
                    renderGpuChoices(effectName, i == 0 ? gameGpu : rowGpus[i - 1]);
                    ui::endPopup();
                }
            }
            if (timingLabel[0])
            {
                ImGui::PushFont(nullptr, FontSize::small);
                ImGui::SetCursorScreenPos(ImVec2(timingX + std::max(0.0f, timingWidth - timingText), rowMin.y + (rowH - ImGui::GetFontSize()) * 0.5f));
                ImGui::TextColored(palette.faint, "%s", timingLabel);
                ImGui::PopFont();
                ImGui::SetItemTooltip("GPU time for this effect, smoothed");
            }
            ImGui::SetCursorScreenPos(ImVec2(dotsX, inRowY));
            if (ui::moreButton("...##actions", dotsWidth, ImGui::IsPopupOpen("effect_context")))
                ImGui::OpenPopup("effect_context");
            ImGui::SetItemTooltip(severalGpus ? "Reset, insert, move, GPU, remove (or right-click the name)" : "Reset, insert, move, remove (or right-click the name)");
            ImGui::SetNextWindowPos(ImVec2(dotsX + dotsWidth, inRowY + inRowH + ui::px(4.0f)), ImGuiCond_Appearing, ImVec2(1.0f, 0.0f));
            if (ui::beginPopup("effect_context"))
            {
                if (ui::option("Reset to defaults", false))
                {
                    for (auto* param : pEffectRegistry->getParametersForEffect(effectName))
                    {
                        FieldEditor* editor = FieldEditorFactory::instance().getEditor(param->getType());
                        if (editor)
                            editor->resetToDefault(*param);
                    }
                    markEffectValuesChanged(effectName);
                }

                ui::menuSeparator();

                if (ui::option("Insert effects here...", false))
                {
                    insertPosition  = i;
                    inSelectionMode = true;
                    pendingAddEffects.clear();
                }

                const std::optional<size_t> above = drawnNeighbour(drawn, i, false);
                const std::optional<size_t> below = drawnNeighbour(drawn, i, true);
                if (ui::option("Move up", false, above.has_value()) && above)
                    moveIndex = std::make_pair(i, *above);
                if (!above)
                    ImGui::SetItemTooltip("First in the chain");
                if (ui::option("Move down", false, below.has_value()) && below)
                    moveIndex = std::make_pair(i, *below);
                if (!below)
                    ImGui::SetItemTooltip("Last in the chain");

                renderGpuMenu(effectName, i == 0 ? gameGpu : rowGpus[i - 1]);

                ui::menuSeparator();
                if (ui::option(rowKey.empty() ? "Set a key..." : ("Key " + rowKey + "...").c_str(), listeningRow == effectName))
                {
                    listeningRow = effectName;
                    rowKeyProblem.clear();
                }
                ImGui::SetItemTooltip("Then press the key that turns this effect on and off while the game runs");
                if (!rowKey.empty() && ui::option("Clear key", false))
                {
                    pEffectRegistry->setEffectKey(effectName, "");
                    markDefinitionsEdited();
                }

                ui::menuSeparator();
                if (ui::option("Remove", false, true, &palette.bad))
                    removeIndex = i;
                if (rowTechniques[i].size() > 1)
                    ImGui::SetItemTooltip("Removes %s with every technique it has", instanceOfRow(effectName).c_str());

                ui::endPopup();
            }

            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(style.ItemSpacing.x, 0.0f));
            ImGui::SetCursorScreenPos(rowMin);
            ImGui::Dummy(ImVec2(rowWidth, rowH));

            ImGui::PopID();

            if (!treeOpen)
            {
                ImGui::PopStyleVar();
                continue;
            }

            const float contentIndent = ui::px(ui::Size::box) + gap;
            ui::beginPanel();
            ImGui::Indent(contentIndent);
            if (effectFailed)
            {
                ui::panelRow();
                ui::errorText(("Error: " + effectError).c_str());
            }
            else if (pEffectRegistry)
                renderEffectRows(effectName);
            ImGui::Unindent(contentIndent);
            ui::endPanel();
            ImGui::PopStyleVar();
            ImGui::TreePop();
        }
        if (!selectedEffects.empty())
        {
            const ImVec2 end = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddLine(end, ImVec2(end.x + ImGui::GetContentRegionAvail().x, end.y), ImGui::GetColorU32(palette.hairline), 1.0f);
        }

        if (removeIndex && *removeIndex < selectedEffects.size())
        {
            const std::string removed = instanceOfRow(selectedEffects[*removeIndex]);
            std::erase_if(selectedEffects, [&](const std::string& row) { return instanceOfRow(row) == removed; });
            pEffectRegistry->setSelectedEffects(selectedEffects);
            pEffectRegistry->removeEffect(removed);
            markEdited();
        }

        if (moveIndex && moveIndex->first < selectedEffects.size() && moveIndex->second < selectedEffects.size())
        {
            std::swap(selectedEffects[moveIndex->first], selectedEffects[moveIndex->second]);
            pEffectRegistry->setSelectedEffects(selectedEffects);
            markEdited();
        }

        if (isDragging && dragSourceIndex && *dragSourceIndex < selectedEffects.size())
        {
            ImGui::SetTooltip("Moving: %s", selectedEffects[*dragSourceIndex].c_str());

            if (!ImGui::IsMouseDown(0))
            {
                if (dragTargetIndex && *dragTargetIndex != *dragSourceIndex)
                {
                    std::string moving = selectedEffects[*dragSourceIndex];
                    selectedEffects.erase(selectedEffects.begin() + *dragSourceIndex);
                    selectedEffects.insert(selectedEffects.begin() + *dragTargetIndex, moving);
                    pEffectRegistry->setSelectedEffects(selectedEffects);
                    markEdited();
                }
                isDragging = false;
                dragSourceIndex.reset();
                dragTargetIndex.reset();
            }
        }

        ui::groupGap();
        renderGlobalDefinitionsView();

        ui::endScrollArea();
        ui::footer();
        const float applyWidth  = std::max(ui::px(96.0f), ui::buttonWidth("Apply", ui::Kind::Primary));
        const bool  canUndo     = !profileUndo.empty() && profileUndoPath == activeProfilePath;
        const float undoWidth   = ui::buttonWidth("Undo", ui::Kind::Secondary) + style.ItemSpacing.x;
        const bool  justApplied = appliedAt && std::chrono::steady_clock::now() - *appliedAt < std::chrono::milliseconds(1600);
        if (justApplied || waitingForApply || (paramsDirty && !settingsManager.getAutoApply()))
        {
            ImGui::AlignTextToFramePadding();
            if (justApplied)
                ui::badge({Tone::Ok, std::nullopt, "Applied"});
            else
                ui::badge({Tone::Warn, Icon::Warning, "Waits for Apply"}, nullptr, false, "Waits for Apply");
        }
        else if (activeGameName.empty())
            ui::footerNote("No profile for this program", undoWidth + applyWidth);
        else if (activeProfileName.empty())
        {
            const std::optional<std::string> fixed = fixedConfigFile();
            ui::footerNote("Config file " + (fixed ? std::filesystem::path(*fixed).filename().string() : std::string("fixed")) + ", not saved", undoWidth + applyWidth);
        }
        else
        {
            refreshProfileList();
            const auto found = profileGames.find(activeProfileName);
            ui::footerNote("Profile " + activeProfileName + ", " + ui::gamesWords(found == profileGames.end() ? 0 : found->second.size()), undoWidth + applyWidth);
        }
        ui::alignRight(undoWidth + applyWidth);
        ImGui::BeginDisabled(!canUndo);
        const bool undo = ui::button("Undo##profile", ui::Kind::Secondary);
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("%s", canUndo ? (profileUndoWords(readProfileText(activeProfilePath), profileUndo.back()) + " (Ctrl+Z)").c_str()
                                            : "Nothing saved to undo yet: each saved change can be taken back here, the latest first");
        if (undo || (canUndo && !ImGui::GetIO().WantTextInput && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Z)))
            undoProfileChange();
        ui::alignRight(applyWidth);
        if (ui::button("Apply", ui::Kind::Primary, applyWidth))
        {
            applyRequested = true;
            paramsDirty    = false;
            profileDirty   = true;
            appliedAt      = std::chrono::steady_clock::now();
        }
        ImGui::SetItemTooltip("Apply (%s)", settingsManager.getReloadKey().c_str());
    }

    void ImGuiOverlay::bindRowKey(const KeyboardState& keyboard)
    {
        if (listeningRow.empty() || !pEffectRegistry)
            return;
        const std::string label = rowLabelOf(listeningRow, pEffectRegistry->techniquesOf(listeningRow));
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(activePalette().accent, "Press a key for %s", label.c_str());
        ImGui::SameLine();
        if (ui::lineButton("Cancel##rowkey"))
        {
            listeningRow.clear();
            return;
        }
        if (keyboard.lastKeyName.empty())
            return;
        std::vector<KeyUse> others = keysInUse();
        std::erase_if(others, [&](const KeyUse& use) { return use.action == rowKeyAction(label); });
        const std::string taken = keyTakenBy(keyboard.lastKeyName, others);
        if (taken.empty())
        {
            pEffectRegistry->setEffectKey(listeningRow, keyboard.lastKeyName);
            markDefinitionsEdited();
            rowKeyProblem.clear();
        }
        else
            rowKeyProblem = keyboard.lastKeyName + " is " + taken;
        listeningRow.clear();
    }
}
