#include "overlay/overlay_style.hpp"
#include "overlay/palette_names.hpp"

#include <cstdio>
#include <stdexcept>
#include <string>

#include "barlow_regular_font.h"
#include "barlow_semibold_font.h"
#include "barlow_semicondensed_bold_font.h"

namespace vkBasalt
{
    namespace
    {
        OverlayPalette activeColours = overlayPalette(paletteNames[0].word);
    }

    const OverlayPalette& activePalette()
    {
        return activeColours;
    }

    bool OverlayColours::follow(const std::string& wantedScheme, const std::string& wantedAccent)
    {
        if (wantedScheme == scheme && wantedAccent == accent)
            return false;
        if (wantedScheme != scheme)
            desktop = wantedScheme == followDesktop ? desktopColours() : std::nullopt;
        scheme        = wantedScheme;
        accent        = wantedAccent;
        activeColours = overlayPalette(scheme, accent, desktop);
        return true;
    }

    OverlayFonts loadOverlayFonts(ImFontAtlas& atlas)
    {
        const auto add = [&atlas](const unsigned char* data, unsigned int size, const char* name) {
            ImFontConfig config;
            std::snprintf(config.Name, sizeof(config.Name), "%s", name);
            ImFont* font = atlas.AddFontFromMemoryCompressedTTF(data, static_cast<int>(size), FontSize::body, &config);
            if (font == nullptr)
                throw std::runtime_error(std::string("the built-in font ") + name + " could not be loaded");
            return font;
        };
        OverlayFonts fonts;
        fonts.body    = add(barlow_regular_compressed_data, barlow_regular_compressed_size, "Barlow");
        fonts.bold    = add(barlow_semibold_compressed_data, barlow_semibold_compressed_size, "Barlow SemiBold");
        fonts.heading = add(barlow_semicondensed_bold_compressed_data, barlow_semicondensed_bold_compressed_size, "Barlow Semi Condensed SemiBold");
        return fonts;
    }

    float separatorAndButtonRowHeight()
    {
        const ImGuiStyle& style = ImGui::GetStyle();
        return style.ItemSpacing.y * 2.0f + 4.0f * style.FontScaleMain + ImGui::GetFrameHeight();
    }

    void scaleOverlayStyle(ImGuiStyle& style, const ImGuiStyle& base, float scale)
    {
        style = base;
        style.ScaleAllSizes(scale);
        style.FramePadding.y = base.FramePadding.y * scale;
        style.FontScaleMain  = scale;
    }

    void applyOverlayStyle(ImGuiStyle& style, const OverlayPalette& p)
    {
        ImGui::StyleColorsDark(&style);

        style.Alpha             = 1.0f;
        style.FontSizeBase      = FontSize::body;
        style.WindowRounding    = 8.0f;
        style.ChildRounding     = 4.0f;
        style.FrameRounding     = 4.0f;
        style.PopupRounding     = 8.0f;
        style.ScrollbarRounding = 4.0f;
        style.GrabRounding      = 7.0f;
        style.TabRounding       = 4.0f;

        style.WindowPadding       = ImVec2(12.0f, 10.0f);
        style.FramePadding        = ImVec2(12.0f, 8.5f);
        style.ItemSpacing         = ImVec2(8.0f, 8.0f);
        style.ItemInnerSpacing    = ImVec2(8.0f, 6.0f);
        style.CellPadding         = ImVec2(8.0f, 4.0f);
        style.IndentSpacing       = 22.0f;
        style.ScrollbarSize       = 8.0f;
        style.GrabMinSize         = 14.0f;
        style.DisabledAlpha       = 0.45f;
        style.SelectableTextAlign = ImVec2(0.0f, 0.5f);
        style.ButtonTextAlign     = ImVec2(0.5f, 0.5f);

        style.WindowBorderSize = 1.0f;
        style.ChildBorderSize  = 0.0f;
        style.PopupBorderSize  = 1.0f;
        style.FrameBorderSize  = 0.0f;
        style.WindowTitleAlign = ImVec2(0.0f, 0.5f);

        const ImVec4 none(0.0f, 0.0f, 0.0f, 0.0f);
        ImVec4*      c                 = style.Colors;
        c[ImGuiCol_Text]             = p.text;
        c[ImGuiCol_TextDisabled]     = p.disabled;
        c[ImGuiCol_WindowBg]         = p.panel;
        c[ImGuiCol_ChildBg]          = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
        c[ImGuiCol_PopupBg]          = p.raised;
        c[ImGuiCol_Border]           = p.hairline;
        c[ImGuiCol_FrameBg]          = p.row;
        c[ImGuiCol_FrameBgHovered]   = p.control;
        c[ImGuiCol_FrameBgActive]    = p.tint;
        c[ImGuiCol_TitleBg]          = p.bar;
        c[ImGuiCol_TitleBgActive]    = p.bar;
        c[ImGuiCol_Header]           = p.tint;
        c[ImGuiCol_HeaderHovered]    = p.control;
        c[ImGuiCol_HeaderActive]     = p.tint;
        c[ImGuiCol_Button]           = p.control;
        c[ImGuiCol_ButtonHovered]    = p.tint;
        c[ImGuiCol_ButtonActive]     = p.strong;
        c[ImGuiCol_SliderGrab]       = p.accent;
        c[ImGuiCol_SliderGrabActive] = p.accent;
        c[ImGuiCol_Separator]        = p.line;
        c[ImGuiCol_Tab]              = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
        c[ImGuiCol_TabHovered]       = p.control;
        c[ImGuiCol_TabSelected]      = p.tint;
        c[ImGuiCol_PlotLines]        = p.accent;
        c[ImGuiCol_ScrollbarBg]      = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
        c[ImGuiCol_ScrollbarGrab]    = p.edge;
        c[ImGuiCol_NavCursor]        = p.accent;
        c[ImGuiCol_BorderShadow]               = none;
        c[ImGuiCol_TitleBgCollapsed]           = p.bar;
        c[ImGuiCol_MenuBarBg]                  = p.bar;
        c[ImGuiCol_ScrollbarGrabHovered]       = hexColour(0x4A515B);
        c[ImGuiCol_ScrollbarGrabActive]        = p.accent;
        c[ImGuiCol_CheckboxSelectedBg]         = p.accent;
        c[ImGuiCol_CheckMark]                  = p.panel;
        c[ImGuiCol_SeparatorHovered]           = p.edge;
        c[ImGuiCol_SeparatorActive]            = p.accent;
        c[ImGuiCol_ResizeGrip]                 = none;
        c[ImGuiCol_ResizeGripHovered]          = none;
        c[ImGuiCol_ResizeGripActive]           = none;
        c[ImGuiCol_InputTextCursor]            = p.text;
        c[ImGuiCol_TabSelectedOverline]        = none;
        c[ImGuiCol_TabDimmed]                  = none;
        c[ImGuiCol_TabDimmedSelected]          = p.tint;
        c[ImGuiCol_TabDimmedSelectedOverline]  = none;
        c[ImGuiCol_DockingPreview]             = p.tint;
        c[ImGuiCol_DockingEmptyBg]             = p.panel;
        c[ImGuiCol_PlotLinesHovered]           = p.bright;
        c[ImGuiCol_PlotHistogram]              = p.accent;
        c[ImGuiCol_PlotHistogramHovered]       = p.bright;
        c[ImGuiCol_TableHeaderBg]              = p.raised;
        c[ImGuiCol_TableBorderStrong]          = p.edge;
        c[ImGuiCol_TableBorderLight]           = p.line;
        c[ImGuiCol_TableRowBg]                 = none;
        c[ImGuiCol_TableRowBgAlt]              = p.row;
        c[ImGuiCol_TextLink]                   = p.info;
        c[ImGuiCol_TextSelectedBg]             = p.tint;
        c[ImGuiCol_TreeLines]                  = p.line;
        c[ImGuiCol_DragDropTarget]             = p.accent;
        c[ImGuiCol_DragDropTargetBg]           = p.tint;
        c[ImGuiCol_UnsavedMarker]              = p.warn;
        c[ImGuiCol_NavWindowingHighlight]      = p.accent;
        c[ImGuiCol_NavWindowingDimBg]          = none;
        c[ImGuiCol_ModalWindowDimBg]           = none;
    }
}
