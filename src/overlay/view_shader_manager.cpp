#include "imgui_overlay.hpp"
#include "config_serializer.hpp"
#include "logger.hpp"
#include "shader_cache.hpp"
#include "overlay/widgets.hpp"

#include <algorithm>
#include <cstdio>

#include "imgui.h"

namespace vkBasalt
{
    namespace
    {
        bool isUnder(const std::string& path, const std::string& pack)
        {
            return path == pack || path.starts_with(pack.ends_with('/') ? pack : pack + "/");
        }

        void putFoundUnder(const std::string& pack, std::vector<std::string>& folders, const std::vector<std::string>& found)
        {
            std::erase_if(folders, [&](const std::string& path) { return isUnder(path, pack); });
            folders.insert(folders.end(), found.begin(), found.end());
            std::sort(folders.begin(), folders.end());
            folders.erase(std::unique(folders.begin(), folders.end()), folders.end());
        }
    }

    void ImGuiOverlay::saveShaderPacks()
    {
        ShaderManagerConfig config;
        config.parentDirectories      = shaderMgrParentDirs;
        config.discoveredShaderPaths  = shaderMgrShaderPaths;
        config.discoveredTexturePaths = shaderMgrTexturePaths;
        shaderMgrSaveFailed           = !ConfigSerializer::saveShaderManagerConfig(config);
        shaderPathsChanged            = true;
    }

    void ImGuiOverlay::addShaderPack(const std::string& folder)
    {
        if (std::find(shaderMgrParentDirs.begin(), shaderMgrParentDirs.end(), folder) == shaderMgrParentDirs.end())
        {
            shaderMgrParentDirs.push_back(folder);
            saveShaderPacks();
        }
        shaderMgrRescanProblem.clear();
        packLooks.start(folder, lookInPack);
    }

    void ImGuiOverlay::takeSearchedPacks()
    {
        const std::vector<PackFolders> finished = packLooks.takeFinished();
        if (finished.empty())
            return;
        for (const PackFolders& found : finished)
        {
            putFoundUnder(found.folder, shaderMgrShaderPaths, found.shaders);
            putFoundUnder(found.folder, shaderMgrTexturePaths, found.textures);
            if (found.problem.empty())
                continue;
            shaderMgrRescanProblem += (shaderMgrRescanProblem.empty() ? "" : "\n") + found.problem;
            Logger::warn("Shader Manager: " + found.problem);
        }
        Logger::info("Shader Manager: Found " + std::to_string(shaderMgrShaderPaths.size()) + " shader paths, " + std::to_string(shaderMgrTexturePaths.size())
                     + " texture paths");
        saveShaderPacks();
    }

    void ImGuiOverlay::renderShaderManagerView()
    {
        if (!shaderMgrInitialized)
        {
            ShaderManagerConfig config = ConfigSerializer::loadShaderManagerConfig();
            shaderMgrParentDirs = config.parentDirectories;
            shaderMgrShaderPaths = config.discoveredShaderPaths;
            shaderMgrTexturePaths = config.discoveredTexturePaths;
            shaderMgrInitialized = true;
        }

        const OverlayPalette& palette = activePalette();
        const auto lastPart = [](const std::string& path) {
            const size_t slash = path.find_last_of('/');
            return slash == std::string::npos || slash + 1 == path.size() ? path : path.substr(slash + 1);
        };
        const auto relative = [&](const std::string& path) {
            for (const std::string& pack : shaderMgrParentDirs)
                if (isUnder(path, pack))
                    return lastPart(pack) + path.substr(pack.size());
            return homeShortened(path);
        };
        const auto under = [](const std::vector<std::string>& paths, const std::string& pack) {
            return std::count_if(paths.begin(), paths.end(), [&](const std::string& path) { return isUnder(path, pack); });
        };
        const auto removeButton = [&](const char* removeLabel, float rowStart, float rowWidth, const char* tip) {
            const float button = ui::px(ui::Size::inRow);
            ImGui::SameLine();
            ImGui::SetCursorScreenPos(ImVec2(rowStart + rowWidth - button, ImGui::GetCursorScreenPos().y + (ui::px(ui::Size::control) - button) * 0.5f));
            return ui::iconButton(removeLabel, Icon::Close, tip);
        };
        const auto pathRow = [&](const char* removeLabel, const std::string& path, const char* tip) {
            ui::panelRow(ui::Size::control);
            const float rowStart = ImGui::GetCursorScreenPos().x;
            const float rowWidth = ImGui::GetContentRegionAvail().x;
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(ui::elideStart(relative(path), rowWidth - ui::px(ui::Size::inRow) - ui::px(ui::Size::gap)).c_str());
            ImGui::SetItemTooltip("%s", path.c_str());
            return removeButton(removeLabel, rowStart, rowWidth, tip);
        };

        ui::heading("Shaders");
        ui::beginScrollArea("##shadersbody");

        ImGui::AlignTextToFramePadding();
        ui::sectionLabel("Packs");
        ImGui::SetItemTooltip("Folders holding ReShade shader packs, saved for every game.\nEach is searched for Shaders/ and Textures/ folders.");
        ui::alignRight(ui::buttonWidth("Browse...") + ImGui::GetStyle().ItemSpacing.x + ui::buttonWidth("Rescan all"));
        if (ui::button("Browse..."))
            pickPath({OverlaySection::Shaders, "Choose a shader pack", "", [this](const std::string& folder) { addShaderPack(folder); }}, "");

        ImGui::SameLine();
        if (ui::button("Rescan all"))
        {
            shaderMgrRescanProblem.clear();
            for (const std::string& pack : shaderMgrParentDirs)
                packLooks.start(pack, lookInPack);
        }
        ImGui::SetItemTooltip("Looks again in every pack for its Shaders and Textures folders");
        if (!shaderMgrRescanProblem.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, palette.bad);
            ImGui::TextWrapped("%s", shaderMgrRescanProblem.c_str());
            ImGui::PopStyleColor();
        }
        int removeIdx = -1;
        ui::beginPanel();
        if (shaderMgrParentDirs.empty())
        {
            ui::panelRow();
            ui::note("No packs");
        }
        for (size_t i = 0; i < shaderMgrParentDirs.size(); i++)
        {
            ImGui::PushID(static_cast<int>(i));
            const std::string& pack     = shaderMgrParentDirs[i];
            ui::panelRow(ui::Size::tallRow);
            const float        rowStart = ImGui::GetCursorScreenPos().x;
            const float        rowWidth = ImGui::GetContentRegionAvail().x;
            const long         shaders  = under(shaderMgrShaderPaths, pack);
            const long         textures = under(shaderMgrTexturePaths, pack);
            const bool         looking  = packLooks.looking(pack);
            char               found[64] = "looking...";
            if (!looking)
                std::snprintf(found, sizeof(found), "%ld shader, %ld texture %s", shaders, textures, textures == 1 ? "folder" : "folders");
            const float        foundW   = ImGui::CalcTextSize(found).x;
            const float        textRoom = rowWidth - ui::px(ui::Size::inRow) - foundW - 2.0f * ui::px(ui::Size::gap);
            ImGui::BeginGroup();
            ImGui::PushFont(ui::fonts().bold, FontSize::label);
            ImGui::TextUnformatted(ui::elideStart(lastPart(pack), textRoom).c_str());
            ImGui::PopFont();
            ImGui::PushFont(nullptr, FontSize::caption);
            ImGui::TextColored(palette.muted, "%s", ui::elideStart(homeShortened(pack), textRoom).c_str());
            ImGui::PopFont();
            ImGui::EndGroup();
            ImGui::SetItemTooltip("%s", pack.c_str());
            ImGui::SameLine();
            ImGui::SetCursorScreenPos(ImVec2(rowStart + rowWidth - ui::px(ui::Size::inRow) - ui::px(ui::Size::gap) - foundW, ImGui::GetCursorScreenPos().y));
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(shaders == 0 && !looking ? palette.warn : palette.muted, "%s", found);
            if (removeButton("X##pack", rowStart, rowWidth, "Remove this pack and the folders found in it"))
                removeIdx = static_cast<int>(i);
            ImGui::PopID();
        }
        ui::endPanel();

        if (removeIdx >= 0)
        {
            const std::string removed = shaderMgrParentDirs[static_cast<size_t>(removeIdx)];
            packLooks.stop(removed);
            putFoundUnder(removed, shaderMgrShaderPaths, {});
            putFoundUnder(removed, shaderMgrTexturePaths, {});
            shaderMgrParentDirs.erase(shaderMgrParentDirs.begin() + removeIdx);
            saveShaderPacks();
        }
        ui::groupGap();
        ui::sectionLabel("Found in the packs");
        const std::string shaderCount = std::to_string(shaderMgrShaderPaths.size());
        if (ui::disclosure("shaderfolders", "Shader folders", palette.text, ImGui::GetContentRegionAvail().x, shaderCount.c_str()))
        {
            if (shaderMgrShaderPaths.empty())
                ui::note("None found");
            else
            {
                ui::beginPanel();
                int removeShaderIdx = -1;
                for (size_t i = 0; i < shaderMgrShaderPaths.size(); i++)
                {
                    ImGui::PushID(static_cast<int>(i));
                    if (pathRow("X##shader", shaderMgrShaderPaths[i], "Leave this folder out"))
                        removeShaderIdx = static_cast<int>(i);
                    ImGui::PopID();
                }
                ui::endPanel();
                if (removeShaderIdx >= 0)
                {
                    shaderMgrShaderPaths.erase(shaderMgrShaderPaths.begin() + removeShaderIdx);
                    saveShaderPacks();
                }
            }
            ImGui::TreePop();
        }

        const std::string textureCount = std::to_string(shaderMgrTexturePaths.size());
        if (ui::disclosure("texturefolders", "Texture folders", palette.text, ImGui::GetContentRegionAvail().x, textureCount.c_str()))
        {
            if (shaderMgrTexturePaths.empty())
                ui::note("None found");
            else
            {
                ui::beginPanel();
                int removeTextureIdx = -1;
                for (size_t i = 0; i < shaderMgrTexturePaths.size(); i++)
                {
                    ImGui::PushID(static_cast<int>(i) + 1000);
                    if (pathRow("X##texture", shaderMgrTexturePaths[i], "Leave this folder out"))
                        removeTextureIdx = static_cast<int>(i);
                    ImGui::PopID();
                }
                ui::endPanel();
                if (removeTextureIdx >= 0)
                {
                    shaderMgrTexturePaths.erase(shaderMgrTexturePaths.begin() + removeTextureIdx);
                    saveShaderPacks();
                }
            }
            ImGui::TreePop();
        }

        ui::groupGap();
        ui::sectionLabel("Test");
        renderShaderTestSection();
        if (shaderTestComplete)
            renderShaderTestResults(shaderTestResults);
        ui::endScrollArea();

        ui::footer();
        if (ui::button("Clear compiled effects"))
        {
            clearShaderCache();
            applyRequested = true;
        }
        ImGui::SetItemTooltip("Every ReShade effect compiles again; the GPU driver's own shader cache is not touched");
        if (shaderTestRunning)
        {
            ui::alignRight(ui::buttonWidth("Cancel test"));
            if (ui::button("Cancel test") && shaderTestRun)
                shaderTestRun->cancelled.store(true);
            ImGui::SetItemTooltip("Stops after the shader being compiled now");
        }
        else
        {
            ui::alignRight(ui::buttonWidth("Test all shaders", ui::Kind::Primary));
            ImGui::BeginDisabled(shaderMgrShaderPaths.empty());
            if (ui::button("Test all shaders", ui::Kind::Primary))
                startShaderTest();
            ImGui::EndDisabled();
            ImGui::SetItemTooltip("%s", shaderMgrShaderPaths.empty() ? "No shader folders yet: add a pack"
                                                                     : "Compile every .fx shader in the shader folders to find the ones that fail");
        }
    }

}
