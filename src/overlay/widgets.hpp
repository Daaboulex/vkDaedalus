#ifndef WIDGETS_HPP_INCLUDED
#define WIDGETS_HPP_INCLUDED

#include <cstddef>
#include <string>
#include <vector>

#include "imgui.h"

#include "overlay/frame_draw.hpp"
#include "overlay/overlay_style.hpp"
#include "overlay/status_badge.hpp"

namespace vkBasalt::ui
{
    struct Size
    {
        static constexpr float control     = 32.0f;
        static constexpr float inRow       = 26.0f;
        static constexpr float row         = 40.0f;
        static constexpr float tallRow     = 52.0f;
        static constexpr float badge       = 22.0f;
        static constexpr float rowBadge    = 18.0f;
        static constexpr float box         = 18.0f;
        static constexpr float knob        = 14.0f;
        static constexpr float track       = 4.0f;
        static constexpr float valueColumn = 64.0f;
        static constexpr float nameColumn  = 140.0f;
        static constexpr float labelColumn = 124.0f;
        static constexpr float controlWidth = 190.0f;
        static constexpr float radius      = 4.0f;
        static constexpr float surface     = 8.0f;
        static constexpr float gap         = 8.0f;
        static constexpr float switchWidth = 34.0f;
        static constexpr float groupGap    = 16.0f;
        static constexpr float cardPadX    = 16.0f;
        static constexpr float cardPadY    = 8.0f;
    };

    enum class Kind
    {
        Primary,
        Secondary,
        Quiet,
        Danger
    };

    enum class Mark
    {
        Measured,
        Estimated,
        Absent,
        Sum
    };

    struct BarPart
    {
        double value = 0.0;
        ImVec4 colour;
    };

    struct StatusBadge
    {
        Badge       shown;
        std::string tip;
    };

    void                beginFrame(const OverlayFonts& fonts);
    const OverlayFonts& fonts();
    float               px(float designUnits);
    float               eased(ImGuiID id, const char* channel, bool on);

    float     buttonWidth(const char* label, Kind kind = Kind::Secondary, bool inRow = false);
    bool      button(const char* label, Kind kind = Kind::Secondary, float width = 0.0f, const ImVec4* border = nullptr);
    bool      rowButton(const char* label, float width = 0.0f, const ImVec4* border = nullptr);
    bool      lineButton(const char* label);
    bool      iconButton(const char* label, Icon icon, const char* tip = nullptr);
    bool      beginScrollArea(const char* id, float keptBelow = 0.0f);
    void      endScrollArea();
    TileState pressable(const char* label, const LayoutRect& rect, Kind kind, bool enabled = true);
    TileState railItem(const char* label, const LayoutRect& rect, bool selected);
    TileState switchAtRight(const char* label, bool on, bool enabled = true);
    bool      listItem(const char* label, const char* tag, bool enabled = true);
    bool      folderItem(const char* name);
    bool      fileItem(const char* name);
    bool      disclosure(const char* id, const char* shown, const ImVec4& ink, float maxWidth, const char* trailing = nullptr, bool openAtFirst = false,
                         const char* under = nullptr);
    bool      disclosureOpen(const char* id);
    bool      tab(const char* label, bool selected, float width = 0.0f);
    bool      checkbox(const char* label, bool* value);
    bool      menuCheckbox(const char* label, bool* value);
    bool      toggle(const char* label, bool* value);
    bool      toggle(const char* label, const char* shown, bool* value);
    float     switchLeft();
    bool      slider(const char* label, ImGuiDataType type, void* value, const void* lowest, const void* highest, const char* format = nullptr,
                     ImGuiSliderFlags flags = 0, float designHeight = Size::control);
    bool      sliderFloat(const char* label, float* value, float lowest, float highest, const char* format = "%.3f", ImGuiSliderFlags flags = 0);
    bool      sliderInt(const char* label, int* value, int lowest, int highest, ImGuiSliderFlags flags = 0);
    bool      parameterSlider(const char* label, ImGuiDataType type, void* value, int components, const void* lowest, const void* highest, const char* format);
    bool      parameterChoice(const char* label, int* value, const std::vector<std::string>& items);
    bool      parameterSwitch(const char* label, bool* value);
    bool      parameterSegments(const char* label, int* value, const std::vector<std::string>& items);
    bool      parameterColour(const char* label, float* colour, int components);
    bool      parameterNameWasCut();
    bool      beginCombo(const char* label, const char* preview, float width = 0.0f, const ImVec4* swatch = nullptr);
    bool      colourChoice(const char* label, float (&colour)[3], float width);
    void      endCombo();
    bool      beginPopup(const char* id);
    bool      beginContextMenu(const char* id);
    bool      beginSubmenu(const char* label);
    void      endSubmenu();
    void      endPopup();
    void      pushMenuSpacing();
    void      menuSeparator();
    void      popupTitle(const char* text);
    void      errorText(const char* text);
    void      rightAlign(float width);
    std::string elideStart(const std::string& text, float room);
    float     textWithin(const ImVec2& at, float to, const std::string& words, const ImVec4& ink, float fontSize, ImFont* font = nullptr);
    void      sliderRowBegin(const char* text, const char* value);
    void      sliderRowEnd(const char* value);
    void      noteBox(const char* text, const ImVec4& ink);
    void      pushPopupPadding();
    bool      option(const char* label, bool selected, bool enabled = true, const ImVec4* ink = nullptr);
    bool      moreButton(const char* label, float width, bool menuOpen);
    void      groupGap();
    void      popupShadow();
    bool      textField(const char* label, char* buffer, size_t size, const char* hint = "", float width = 0.0f, ImGuiInputTextFlags flags = 0);
    bool      intField(const char* label, int* value, int lowest, int highest);

    void heading(const char* text);
    void sectionLabel(const char* text);
    void sectionLabel(const char* text, const char* scope, const char* tooltip);
    void label(const char* text);
    void nameEndsWithLastItem();
    bool resetMark(const char* what, bool changed, const std::string& defaultShown);
    float     resetMarkRoom();
    void note(const char* text);
    void rowNote(const char* text, const ImVec4& ink);
    void notef(const char* format, ...) IM_FMTARGS(1);
    float  badgeWidth(const Badge& shown, bool inRow = false);
    size_t badgesBeside(const std::vector<StatusBadge>& badges, float keptAtRight);
    void   badgesBelow(const std::vector<StatusBadge>& badges, size_t drawn);
    void   badge(const Badge& shown, const char* tip = nullptr, bool inRow = false, const char* id = nullptr);
    float  rowBadgeHeight();
    bool   badgeAt(const Badge& shown, const ImVec2& at, const char* id = nullptr, const char* tip = nullptr, bool clickable = false);
    float  nextLaunchRoom(bool pending);
    void   nextLaunch(const char* what, bool pending);
    void   nextLaunchAtRight(const char* what, bool pending);
    void   itemDot(Tone tone);
    void divider();
    void alignRight(float width);
    void atColumn(float x);
    float heightLeftAboveFooter();
    void  footer();
    void  footerNote(const std::string& text, float keptAtRight = 0.0f);
    void  twoLineName(const std::string& title, const std::string& name, const std::string& detail, float keptAtRight);
    void  drawChevron(ImDrawList* list, ImVec2 centre, float size, float open, ImU32 colour);

    std::string gamesWords(size_t games);

    void beginPanel();
    void endPanel();
    void panelRow(float designHeight = Size::row, float contentHeight = Size::control);
    void factRow(const char* label, const char* value, Mark mark = Mark::Measured, const ImVec4* swatch = nullptr);
    void factCell(const char* label, const char* value, Mark mark, const ImVec4* swatch, float width);
    void meter(const char* id, const char* label, float fraction, const char* value, float width);
    void splitBar(const std::vector<BarPart>& parts);
    void pathStep(const char* id, const char* name, const char* where, bool stressed, bool doubtful, bool first, bool last);
}

#endif
