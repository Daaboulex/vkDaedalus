#include "imgui_overlay.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <utility>

#include "overlay/widgets.hpp"

#include "imgui.h"

namespace vkBasalt
{
    void ImGuiOverlay::pickPath(PathPicker wanted, const std::string& from)
    {
        closePicker();
        const char* home    = std::getenv("HOME");
        pathPicker          = std::move(wanted);
        pathPicker->startAt = {"/", home != nullptr ? home : "", from};
        std::erase(pathPicker->startAt, "");
        openPickerStart();
    }

    void ImGuiOverlay::openPickerStart()
    {
        const std::string folder = pathPicker->startAt.back();
        pathPicker->startAt.pop_back();
        openPickerFolder(folder);
    }

    void ImGuiOverlay::openPickerFolder(const std::string& folder)
    {
        pickerLooks.stop(pathPicker->asked);
        pathPicker->asked   = folder;
        pathPicker->askedAt = std::chrono::steady_clock::now();
        pickerLooks.start(folder, [ending = pathPicker->fileEnding](const std::string& asked, const std::function<bool()>& stopped) {
            return listFolder(asked, ending, stopped);
        });
    }

    void ImGuiOverlay::takePickerFolder()
    {
        for (FolderListing& listing : pickerLooks.takeFinished())
        {
            const bool first = pathPicker->here.folder.empty();
            pathPicker->asked.clear();
            pathPicker->problem = listing.problem;
            if (first && !listing.problem.empty() && !pathPicker->startAt.empty())
                openPickerStart();
            else if (first || listing.problem.empty())
                pathPicker->here = std::move(listing);
        }
    }

    void ImGuiOverlay::closePicker()
    {
        if (pathPicker)
            pickerLooks.stop(pathPicker->asked);
        pathPicker.reset();
    }

    void ImGuiOverlay::renderPathPicker()
    {
        const OverlayPalette& palette      = activePalette();
        const FolderListing&  here         = pathPicker->here;
        const bool            wantsFile    = !pathPicker->fileEnding.empty();
        const bool            reading      = !pathPicker->asked.empty();
        const float           gap          = ImGui::GetStyle().ItemSpacing.x;
        const auto            inside       = [&](const std::string& name) { return (std::filesystem::path(here.folder) / name).string(); };
        const bool            clickedAgain = ImGui::GetIO().MouseClickedLastCount[ImGuiMouseButton_Left] > 1;
        std::string           entered;
        std::string           picked;

        ui::heading(pathPicker->title.c_str());
        const float up = ui::buttonWidth("Up");
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(palette.secondary, "%s", ui::elideStart(homeShortened(here.folder), ImGui::GetContentRegionAvail().x - up - gap).c_str());
        ImGui::SetItemTooltip("%s", here.folder.c_str());
        ui::alignRight(up);
        ImGui::BeginDisabled(here.above.empty());
        if (ui::button("Up"))
            entered = here.above;
        ImGui::EndDisabled();
        ImGui::SetItemTooltip("%s", here.above.empty() ? "Nothing is above this folder" : here.above.c_str());
        if (reading && std::chrono::steady_clock::now() - pathPicker->askedAt > std::chrono::milliseconds(300))
            ui::note(("Reading " + homeShortened(pathPicker->asked)).c_str());
        else if (!reading && !pathPicker->problem.empty())
            ui::errorText(pathPicker->problem.c_str());

        ui::beginScrollArea(("##in " + here.folder).c_str());
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, 0.0f));
        ImGuiListClipper inView;
        inView.Begin(static_cast<int>(here.folders.size() + here.files.size()), ui::px(ui::Size::control));
        while (inView.Step())
            for (size_t row = static_cast<size_t>(inView.DisplayStart); row < static_cast<size_t>(inView.DisplayEnd); row++)
            {
                const bool         isFolder = row < here.folders.size();
                const std::string& name     = isFolder ? here.folders[row] : here.files[row - here.folders.size()];
                ImGui::PushID(static_cast<int>(row));
                if (isFolder && ui::folderItem(name.c_str()) && !clickedAgain)
                    entered = inside(name);
                else if (!isFolder && ui::fileItem(name.c_str()))
                    picked = inside(name);
                ImGui::PopID();
            }
        if (!here.folder.empty() && here.folders.empty() && here.files.empty())
            ui::note(wantsFile ? ("No folders and no " + pathPicker->fileEnding + " files here").c_str() : "No folders here");
        ImGui::PopStyleVar();
        ui::endScrollArea();

        ui::footer();
        const char* use = "Use this folder";
        ui::rightAlign(ui::buttonWidth("Cancel") + (wantsFile ? 0.0f : gap + ui::buttonWidth(use, ui::Kind::Primary)));
        const bool cancelled = ui::button("Cancel");
        if (!wantsFile)
        {
            ImGui::SameLine();
            if (ui::button(use, ui::Kind::Primary))
                picked = here.folder;
        }

        if (!picked.empty())
        {
            const auto chosen = std::move(pathPicker->chosen);
            closePicker();
            chosen(picked);
        }
        else if (cancelled)
            closePicker();
        else if (!entered.empty())
            openPickerFolder(entered);
    }
}
