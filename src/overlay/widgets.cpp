#include "overlay/widgets.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <optional>
#include <stdexcept>
#include <string>

#include "imgui_internal.h"
#include "overlay/elide_start.hpp"
#include "overlay/motion.hpp"
#include "overlay/ui_map.hpp"

namespace vkBasalt::ui
{
    namespace
    {
        const OverlayFonts* frameFonts = nullptr;

        struct SliderDrawn
        {
            ImGuiID     id      = 0;
            bool        typable = false;
            std::string label;
        };
        SliderDrawn lastSlider;

        struct Panel
        {
            ImVec2 start;
            float  width         = 0.0f;
            float  rowBottom     = 0.0f;
            float  contentBottom = 0.0f;
            int    rows          = 0;
        };
        std::array<Panel, 4> panels;
        size_t               panelDepth = 0;

        struct NameEnd
        {
            ImVec2 at;
            float  height = 0.0f;
        };
        NameEnd lastName;
        ImVec2  sliderRowAt;
        float   sliderRowWidth = 0.0f;

        struct SwitchDrawn
        {
            ImGuiID id   = 0;
            float   left = 0.0f;
        };
        SwitchDrawn lastSwitch;

        constexpr float resetSide = 14.0f;

        const OverlayPalette& palette()
        {
            return activePalette();
        }

        ImVec4 withAlpha(const ImVec4& c, float alpha)
        {
            return ImVec4(c.x, c.y, c.z, c.w * alpha);
        }

        ImU32 u32(const ImVec4& c)
        {
            return ImGui::GetColorU32(c);
        }

        float paddingFor(float designHeight)
        {
            return std::max(0.0f, (px(designHeight) - ImGui::GetFontSize()) * 0.5f);
        }

        void pointAt(bool hovered)
        {
            if (hovered)
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }

        float easedSoFar(ImGuiID id, const char* channel)
        {
            return ImGui::GetStateStorage()->GetFloat(ImGui::GetIDWithSeed(channel, nullptr, id), 0.0f);
        }

        std::string shownPart(const char* label)
        {
            return std::string(label, ImGui::FindRenderedTextEnd(label));
        }

        bool nameWasCut = false;

        void drawParameterName(const char* label, const ImVec2& at, float room, float lineH)
        {
            const float       textY = at.y + (lineH - ImGui::GetFontSize()) * 0.5f;
            const std::string name  = shownPart(label);
            const float       width = ImGui::CalcTextSize(name.c_str()).x;
            nameWasCut              = width > room;
            lastName                = {ImVec2(at.x + std::min(width, room), at.y), lineH};
            ImGui::PushStyleColor(ImGuiCol_Text, activePalette().secondary);
            ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), ImVec2(at.x, textY), ImVec2(at.x + room, textY + ImGui::GetFontSize()), at.x + room, name.c_str(),
                                      nullptr, nullptr);
            ImGui::PopStyleColor();
        }

        float parameterName(const char* label)
        {
            const ImVec2 at    = ImGui::GetCursorScreenPos();
            const float  nameW = px(Size::nameColumn);
            const float  lineH = px(Size::control);
            drawParameterName(label, at, nameW - resetMarkRoom(), lineH);
            const float right = at.x + ImGui::GetContentRegionAvail().x;
            ImGui::Dummy(ImVec2(nameW, lineH));
            ImGui::SameLine(0.0f, 0.0f);
            return right;
        }

        void placeBefore(float right, float width)
        {
            const ImVec2 at = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(ImVec2(std::max(at.x, right - width), at.y));
        }

        bool lastSliderTypable()
        {
            return lastSlider.typable && lastSlider.id != 0 && GImGui->LastItemData.ID == lastSlider.id;
        }

        bool typeOnClick(const ImVec2& itemSize)
        {
            ImGuiContext&     g      = *GImGui;
            const ImGuiID     slider = lastSlider.id;
            const std::string name   = "value " + lastSlider.label;
            ImGui::PushID(static_cast<int>(slider));
            const bool clicked = ImGui::InvisibleButton(name.c_str(), itemSize);
            ImGui::PopID();
            const bool hovered = ImGui::IsItemHovered();
            pointAt(hovered);
            ImGui::SetItemTooltip("Click to type a value, or Ctrl+click the slider");
            if (clicked)
            {
                ImGui::ActivateItemByID(slider);
                g.NavNextActivateFlags = ImGuiActivateFlags_PreferInput;
            }
            return hovered;
        }

        void underline(const ImVec2& textAt, const ImVec2& textSize, const ImVec4& ink)
        {
            ImGui::GetWindowDrawList()->AddLine(ImVec2(textAt.x, textAt.y + textSize.y), ImVec2(textAt.x + textSize.x, textAt.y + textSize.y), u32(ink), 1.0f);
        }

        void parameterValue(const char* values, float width, bool typable, float designHeight = Size::control)
        {
            const ImVec2 at      = ImGui::GetCursorScreenPos();
            const float  lineH   = px(designHeight);
            const float  textY   = at.y + (lineH - ImGui::GetFontSize()) * 0.5f;
            const ImVec2 size    = ImGui::CalcTextSize(values);
            const ImVec2 textAt(std::max(at.x, at.x + width - size.x), textY);
            const bool   hovered = typable && typeOnClick(ImVec2(width, lineH));
            if (!typable)
                ImGui::Dummy(ImVec2(width, lineH));
            const ImVec4 ink = hovered ? palette().accent : ImGui::GetStyleColorVec4(ImGuiCol_Text);
            ImGui::PushStyleColor(ImGuiCol_Text, ink);
            ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), textAt, ImVec2(at.x + width, textY + ImGui::GetFontSize()), at.x + width, values, nullptr, &size);
            ImGui::PopStyleColor();
            if (hovered)
                underline(textAt, ImVec2(std::min(size.x, width), ImGui::GetFontSize()), ink);
        }

        struct Look
        {
            ImVec4 rest;
            ImVec4 hover;
            ImVec4 press;
            ImVec4 ink;
            ImVec4 border;
            ImVec4 borderHover;
        };

        Look lookOf(Kind kind)
        {
            const OverlayPalette& p = palette();
            const ImVec4          none(0.0f, 0.0f, 0.0f, 0.0f);
            switch (kind)
            {
                case Kind::Primary: return {p.strong, mix(p.strong, p.accent, 0.22f), mix(p.strong, p.bar, 0.25f), p.onStrong, none, none};
                case Kind::Quiet: return {withAlpha(p.control, 0.0f), p.control, p.tint, p.text, none, none};
                case Kind::Danger: return {mix(p.bad, p.panel, 0.3f), p.bad, mix(p.bad, p.bar, 0.25f), p.onStrong, none, none};
                case Kind::Secondary: break;
            }
            return {p.control, mix(p.control, p.accent, 0.12f), mix(p.control, p.accent, 0.22f), p.text, p.edge, mix(p.edge, p.accent, 0.45f)};
        }

        void paint(ImDrawList* list, const ImRect& box, const Look& look, float hover, bool pressed)
        {
            const float rounding = px(Size::radius);
            list->AddRectFilled(box.Min, box.Max, u32(pressed ? look.press : mix(look.rest, look.hover, hover)), rounding);
            if (look.border.w > 0.0f)
                list->AddRect(box.Min, box.Max, u32(mix(look.border, look.borderHover, hover)), rounding, 1.0f);
        }

        bool kitButton(const char* label, Kind kind, float width, float designHeight, float designPadX, const ImVec4* border, bool drawLabel = true)
        {
            Look look = lookOf(kind);
            if (border != nullptr)
            {
                look.border      = *border;
                look.borderHover = *border;
            }
            const bool bold = kind == Kind::Primary || kind == Kind::Danger;
            if (bold)
                ImGui::PushFont(frameFonts != nullptr ? frameFonts->bold : nullptr, FontSize::body);
            const ImGuiID id       = ImGui::GetID(label);
            const ImVec2  padding(px(designPadX), paddingFor(designHeight));
            const ImVec2  textSize = ImGui::CalcTextSize(label, nullptr, true);
            const ImVec2  at       = ImGui::GetCursorScreenPos();
            const ImVec2  size     = ImGui::CalcItemSize(ImVec2(width, 0.0f), textSize.x + padding.x * 2.0f, textSize.y + padding.y * 2.0f);
            const bool    held     = ImGui::GetActiveID() == id && ImGui::IsMouseHoveringRect(at, ImVec2(at.x + size.x, at.y + size.y));
            paint(ImGui::GetWindowDrawList(), ImRect(at, ImVec2(at.x + size.x, at.y + size.y)), look, easedSoFar(id, "hover"), held);

            const ImVec4 none(0.0f, 0.0f, 0.0f, 0.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, padding);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
            ImGui::PushStyleColor(ImGuiCol_Button, none);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, none);
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, none);
            ImGui::PushStyleColor(ImGuiCol_Text, drawLabel ? look.ink : none);
            UiMap::nameNextItem(label);
            const bool pressed = ImGui::Button(label, size);
            ImGui::PopStyleColor(4);
            ImGui::PopStyleVar(2);
            if (bold)
                ImGui::PopFont();
            const bool hovered = ImGui::IsItemHovered();
            eased(id, "hover", hovered);
            pointAt(hovered);
            return pressed;
        }

        template <typename Draw>
        bool fieldLook(const char* label, float width, Draw draw)
        {
            const OverlayPalette& p = palette();
            ImGui::PushID(label);
            ImGui::SetNextItemWidth(width > 0.0f ? width : ImGui::CalcItemWidth());
            ImGui::PushStyleColor(ImGuiCol_FrameBg, p.row);
            ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, mix(p.row, p.accent, 0.06f));
            ImGui::PushStyleColor(ImGuiCol_FrameBgActive, p.row);
            ImGui::PushStyleColor(ImGuiCol_Border, p.edge);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px(10.0f), paddingFor(Size::control)));
            UiMap::nameNextItem(label);
            const bool changed = draw();
            const bool active  = ImGui::IsItemActive();
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor(4);
            if (active)
                ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), u32(p.accent), px(Size::radius), 1.0f);
            ImGui::PopID();
            return changed;
        }
    }

    void beginFrame(const OverlayFonts& fonts)
    {
        frameFonts = &fonts;
        panelDepth = 0;
    }

    const OverlayFonts& fonts()
    {
        static const OverlayFonts none;
        return frameFonts != nullptr ? *frameFonts : none;
    }

    float px(float designUnits)
    {
        return designUnits * ImGui::GetStyle().FontScaleMain;
    }

    float eased(ImGuiID id, const char* channel, bool on)
    {
        ImGuiStorage* storage = ImGui::GetStateStorage();
        const ImGuiID key     = ImGui::GetIDWithSeed(channel, nullptr, id);
        const float   target  = on ? 1.0f : 0.0f;
        const float   value   = approach(storage->GetFloat(key, target), target, ImGui::GetIO().DeltaTime, Motion::hoverSeconds);
        storage->SetFloat(key, value);
        return value;
    }

    float buttonWidth(const char* label, Kind kind, bool inRow)
    {
        const bool bold = kind == Kind::Primary || kind == Kind::Danger;
        if (bold)
            ImGui::PushFont(fonts().bold, FontSize::body);
        const float width = ImGui::CalcTextSize(label, nullptr, true).x + px(inRow ? 20.0f : 28.0f);
        if (bold)
            ImGui::PopFont();
        return width;
    }

    bool button(const char* label, Kind kind, float width, const ImVec4* border)
    {
        return kitButton(label, kind, width, Size::control, 14.0f, border);
    }

    bool rowButton(const char* label, float width, const ImVec4* border)
    {
        return kitButton(label, Kind::Secondary, width, Size::inRow, 10.0f, border);
    }

    bool lineButton(const char* label)
    {
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (px(Size::control) - px(Size::inRow)) * 0.5f);
        return rowButton(label);
    }

    bool tab(const char* label, bool selected, float width)
    {
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float  w  = width > 0.0f ? width : buttonWidth(label, Kind::Quiet);
        if (selected)
            ImGui::GetWindowDrawList()->AddRectFilled(at, ImVec2(at.x + w, at.y + px(Size::control)), u32(palette().tint), px(Size::radius));
        const bool pressed = kitButton(label, Kind::Quiet, w, Size::control, 14.0f, nullptr);
        UiMap::markChecked(ImGui::GetItemID(), selected);
        return pressed;
    }

    bool iconButton(const char* label, Icon icon, const char* tip)
    {
        const float side    = px(Size::inRow);
        const bool  pressed = kitButton(label, Kind::Quiet, side, Size::inRow, 0.0f, nullptr, false);
        const float glyph   = px(12.0f);
        const ImVec2 min    = ImGui::GetItemRectMin();
        drawIcon(ImGui::GetWindowDrawList(), icon, ImVec2(min.x + (side - glyph) * 0.5f, min.y + (side - glyph) * 0.5f), glyph, u32(palette().text));
        if (tip != nullptr)
            ImGui::SetItemTooltip("%s", tip);
        return pressed;
    }

    bool beginScrollArea(const char* id, float keptBelow)
    {
        ImGuiWindow* const card  = ImGui::GetCurrentWindow();
        const float        width = ImGui::GetContentRegionAvail().x;
        const float        pad   = card->WindowPadding.x;
        ImGui::PushClipRect(card->Pos, ImVec2(card->Pos.x + card->Size.x, card->Pos.y + card->Size.y), false);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() - pad);
        ImGui::SetNextWindowContentSize(ImVec2(width, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, 0.0f));
        const bool shown = ImGui::BeginChild(id, ImVec2(width + 2.0f * pad, heightLeftAboveFooter() - keptBelow), ImGuiChildFlags_AlwaysUseWindowPadding);
        for (ImGuiWindow* const onlyUpAndDown : {card, ImGui::GetCurrentWindow()})
            onlyUpAndDown->ScrollMax.x = 0.0f;
        ImGui::PopStyleVar();
        ImGui::PushTextWrapPos(0.0f);
        return shown;
    }

    void endScrollArea()
    {
        ImGui::PopTextWrapPos();
        ImGui::EndChild();
        ImGui::PopClipRect();
    }

    TileState pressable(const char* label, const LayoutRect& rect, Kind kind, bool enabled)
    {
        const TileState state = hitArea(label, rect, enabled);
        const bool      live  = state.hovered && enabled;
        paint(ImGui::GetWindowDrawList(), ImRect(topLeft(rect), bottomRight(rect)), lookOf(kind), eased(ImGui::GetItemID(), "hover", live), state.held && live);
        pointAt(live);
        return state;
    }

    TileState railItem(const char* label, const LayoutRect& rect, bool selected)
    {
        const TileState       state  = hitArea(label, rect, true);
        const ImGuiID         id     = ImGui::GetItemID();
        const OverlayPalette& p      = palette();
        const float           hover  = eased(id, "hover", state.hovered);
        const float           chosen = eased(id, "selected", selected);
        const ImVec4          fill   = mix(withAlpha(p.control, hover), mix(p.tint, p.accent, 0.10f * hover), chosen);
        const float           inset  = px(Size::gap) * 0.5f;
        UiMap::markChecked(id, selected);
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(rect.x + inset, rect.y + inset * 0.5f), ImVec2(rect.right() - inset, rect.bottom() - inset * 0.5f), u32(fill),
                                                  px(Size::radius));
        pointAt(state.hovered);
        return state;
    }

    namespace
    {
        void paintSwitch(ImDrawList* list, const ImVec2& min, float on, float hover)
        {
            const OverlayPalette& p = palette();
            const ImVec2          track(px(Size::switchWidth), px(Size::box));
            const float           inset = px(3.0f);
            const float           knobR = track.y * 0.5f - inset;
            list->AddRectFilled(min, ImVec2(min.x + track.x, min.y + track.y), u32(mix(mix(p.control, p.edge, 0.7f + 0.3f * hover), mix(p.accent, p.bright, 0.12f * hover), on)),
                                track.y * 0.5f);
            list->AddCircleFilled(ImVec2(min.x + inset + knobR + (track.x - 2.0f * (inset + knobR)) * on, min.y + track.y * 0.5f), knobR,
                                  u32(mix(mix(p.muted, p.text, hover), p.panel, on)));
        }
    }

    TileState switchAtRight(const char* label, bool on, bool enabled)
    {
        const float width = px(Size::switchWidth);
        alignRight(width);
        const ImVec2     at = ImGui::GetCursorScreenPos();
        const LayoutRect rect{at.x, at.y, width, px(Size::control)};
        const TileState  state = hitArea(label, rect, enabled);
        const ImGuiID    id    = ImGui::GetItemID();
        const bool       live  = state.hovered && enabled;
        UiMap::markChecked(id, on);
        ImGui::BeginDisabled(!enabled);
        paintSwitch(ImGui::GetWindowDrawList(), ImVec2(at.x, at.y + (rect.h - px(Size::box)) * 0.5f), eased(id, "on", on), eased(id, "hover", live));
        ImGui::EndDisabled();
        lastSwitch = {id, at.x};
        pointAt(live);
        return state;
    }

    bool toggle(const char* label, bool* value)
    {
        return toggle(label, shownPart(label).c_str(), value);
    }

    bool toggle(const char* label, const char* shown, bool* value)
    {
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        if (window->SkipItems)
            return false;
        ImGuiContext& g      = *GImGui;
        const ImGuiID id     = window->GetID(label);
        const float   lineH  = px(Size::control);
        const float   width  = *shown == '\0' ? px(Size::switchWidth) : ImGui::GetContentRegionAvail().x;
        const ImVec2  pos    = window->DC.CursorPos;
        const ImRect  row(pos, ImVec2(pos.x + width, pos.y + lineH));
        const ImVec2  at(row.Max.x - px(Size::switchWidth), pos.y + (lineH - px(Size::box)) * 0.5f);
        lastSwitch = {id, at.x};
        ImGui::ItemSize(row, (lineH - ImGui::GetFontSize()) * 0.5f);
        const auto mapped = [&] {
            IMGUI_TEST_ENGINE_ITEM_INFO(id, label, g.LastItemData.StatusFlags | ImGuiItemStatusFlags_Checkable | (*value ? ImGuiItemStatusFlags_Checked : 0));
        };
        if (!ImGui::ItemAdd(row, id, nullptr, ImGuiItemFlags_AllowOverlap))
        {
            mapped();
            return false;
        }
        bool       hovered = false;
        bool       held    = false;
        const bool pressed = ImGui::ButtonBehavior(row, id, &hovered, &held);
        if (pressed)
        {
            *value = !*value;
            ImGui::MarkItemEdited(id);
        }
        ImGui::RenderNavCursor(row, id);
        if (*shown != '\0')
            drawParameterName(shown, pos, at.x - pos.x - resetMarkRoom(), lineH);
        paintSwitch(window->DrawList, at, eased(id, "on", *value), eased(id, "hover", hovered));
        pointAt(hovered);
        mapped();
        return pressed;
    }

    float switchLeft()
    {
        return lastSwitch.left;
    }

    void nameEndsWithLastItem()
    {
        lastName = {ImVec2(ImGui::GetItemRectMax().x, ImGui::GetItemRectMin().y), ImGui::GetItemRectSize().y};
    }

    float resetMarkRoom()
    {
        return px(resetSide) + 2.0f * px(Size::gap);
    }

    bool resetMark(const char* what, bool changed, const std::string& defaultShown)
    {
        const OverlayPalette& p    = palette();
        const float           side = px(resetSide);
        const float           middle = lastName.at.y + lastName.height * 0.5f;
        const float           left   = lastName.at.x + px(Size::gap);
        const ImRect          area(ImVec2(left, middle - px(Size::inRow) * 0.5f), ImVec2(left + side, middle + px(Size::inRow) * 0.5f));
        const std::string     name  = std::string(what) + " default mark";
        const ImGuiID         id    = ImGui::GetID(name.c_str());
        const ImGuiLastItemData before = GImGui->LastItemData;
        UiMap::nameNextItem(name.c_str());
        const bool visible = ImGui::ItemAdd(area, id, nullptr, ImGuiItemFlags_NoNav);
        UiMap::markChecked(id, changed);
        bool pressed = false;
        if (visible && changed)
        {
            bool hovered = false;
            bool held    = false;
            pressed      = ImGui::ButtonBehavior(area, id, &hovered, &held);
            drawIcon(ImGui::GetWindowDrawList(), Icon::Undo, ImVec2(area.Min.x, middle - side * 0.5f), side, u32(hovered ? p.bright : p.accent));
            pointAt(hovered);
            ImGui::SetItemTooltip("Set back to the default, %s", defaultShown.c_str());
        }
        GImGui->LastItemData = before;
        return pressed;
    }

    namespace
    {
        struct ListRow
        {
            const char* label;
            std::string shown;
            std::string tag;
            bool        enabled = true;
            bool        opens   = false;
        };

        bool listRow(const ListRow& row)
        {
            const OverlayPalette& p      = palette();
            const ImVec2          at     = ImGui::GetCursorScreenPos();
            const float           width  = ImGui::GetContentRegionAvail().x;
            const float           height = px(Size::control);
            ImGui::BeginDisabled(!row.enabled);
            UiMap::nameNextItem(row.label);
            const bool    pressed = ImGui::InvisibleButton(row.label, ImVec2(width, height));
            const ImGuiID id      = ImGui::GetItemID();
            const bool    hovered = ImGui::IsItemHovered();
            const bool    held    = ImGui::IsItemActive() && hovered;
            ImDrawList*   list    = ImGui::GetWindowDrawList();
            const ImRect  box(at, ImVec2(at.x + width, at.y + height));
            Look          look = lookOf(Kind::Secondary);
            look.rest          = withAlpha(p.control, 0.0f);
            look.hover         = p.control;
            look.border        = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
            look.borderHover   = look.border;
            paint(list, box, look, eased(id, "hover", hovered), held);

            const float  padX     = px(Size::gap);
            const float  textY    = at.y + (height - ImGui::GetFontSize()) * 0.5f;
            float        textMaxX = box.Max.x - padX;
            if (!row.tag.empty())
            {
                ImGui::PushFont(nullptr, FontSize::caption);
                const ImVec2 tagSize = ImGui::CalcTextSize(row.tag.c_str());
                list->AddText(ImVec2(textMaxX - tagSize.x, at.y + (height - ImGui::GetFontSize()) * 0.5f), u32(p.muted), row.tag.c_str());
                ImGui::PopFont();
                textMaxX -= tagSize.x + px(Size::gap);
            }
            if (row.opens)
            {
                const float side = px(FontSize::body);
                drawChevron(list, ImVec2(textMaxX - side * 0.5f, box.GetCenter().y), side, 0.0f, u32(p.muted));
                textMaxX -= side + px(Size::gap);
            }
            ImGui::RenderTextEllipsis(list, ImVec2(box.Min.x + padX, textY), ImVec2(textMaxX, textY + ImGui::GetFontSize()), textMaxX, row.shown.c_str(), nullptr,
                                      nullptr);
            ImGui::EndDisabled();
            pointAt(hovered);
            return pressed;
        }
    }

    bool listItem(const char* label, const char* tag, bool enabled)
    {
        return listRow({label, shownPart(label), tag, enabled});
    }

    bool folderItem(const char* name)
    {
        return listRow({name, name, "", true, true});
    }

    bool fileItem(const char* name)
    {
        return listRow({name, name, ""});
    }

    void drawChevron(ImDrawList* list, ImVec2 centre, float size, float open, ImU32 colour)
    {
        const float angle = open * 1.5707963f;
        const float c     = std::cos(angle);
        const float s     = std::sin(angle);
        const auto  at    = [&](float x, float y) { return ImVec2(centre.x + (x * c - y * s) * size, centre.y + (x * s + y * c) * size); };
        list->PathLineTo(at(-0.15f, -0.3f));
        list->PathLineTo(at(0.15f, 0.0f));
        list->PathLineTo(at(-0.15f, 0.3f));
        list->PathStroke(colour, std::max(1.0f, size * 0.13f));
    }

    bool disclosure(const char* id, const char* shown, const ImVec4& ink, float maxWidth, const char* trailing, bool openAtFirst, const char* under)
    {
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        if (window->SkipItems)
            return false;
        ImGuiContext& g       = *GImGui;
        const ImGuiID itemId  = window->GetID(id);
        ImGuiStorage* storage = window->DC.StateStorage;
        bool          open    = storage->GetInt(itemId, openAtFirst ? 1 : 0) != 0;

        const float  lineH    = px(under != nullptr ? Size::row : Size::control);
        const float  gap      = px(Size::gap);
        const float  chevron  = std::max(px(8.0f), ImGui::GetStyle().IndentSpacing - gap);
        const ImVec2 textSize = ImGui::CalcTextSize(shown, nullptr, false);
        const ImVec2 pos      = window->DC.CursorPos;
        const float  width    = std::max(chevron + gap, maxWidth);
        const ImRect box(pos, ImVec2(pos.x + width, pos.y + lineH));
        ImGui::ItemSize(box, (lineH - g.FontSize) * 0.5f);
        if (ImGui::ItemAdd(box, itemId))
        {
            bool hovered = false;
            bool held    = false;
            if (ImGui::ButtonBehavior(box, itemId, &hovered, &held, ImGuiButtonFlags_PressedOnClickRelease))
            {
                open = !open;
                storage->SetInt(itemId, open ? 1 : 0);
            }
            const float  opened = eased(itemId, "open", open);
            const float  hover  = eased(itemId, "hover", hovered);
            const ImVec4 inkNow = mix(ink, palette().bright, 0.35f * hover);
            drawChevron(window->DrawList, ImVec2(pos.x + chevron * 0.5f, pos.y + lineH * 0.5f), chevron, opened, u32(mix(ink, palette().panel, 0.3f)));
            const float textX = pos.x + chevron + gap;
            const float underH = under != nullptr ? px(FontSize::caption) + px(2.0f) : 0.0f;
            const float textY  = pos.y + (lineH - g.FontSize - underH) * 0.5f;
            const float trailingW = trailing != nullptr ? ImGui::CalcTextSize(trailing).x + gap : 0.0f;
            const float textMax   = box.Max.x - trailingW;
            ImGui::PushStyleColor(ImGuiCol_Text, inkNow);
            ImGui::RenderTextEllipsis(window->DrawList, ImVec2(textX, textY), ImVec2(textMax, textY + g.FontSize), textMax, shown, nullptr, &textSize);
            if (under != nullptr)
            {
                const float underY = textY + g.FontSize + px(2.0f);
                ImGui::PushFont(nullptr, FontSize::caption);
                ImGui::RenderTextEllipsis(window->DrawList, ImVec2(textX, underY), ImVec2(textMax, underY + ImGui::GetFontSize()), textMax, under, nullptr, nullptr);
                ImGui::PopFont();
            }
            ImGui::PopStyleColor();
            if (trailing != nullptr)
                window->DrawList->AddText(ImVec2(std::min(textX + textSize.x, textMax) + gap, textY), u32(palette().muted), trailing);
            pointAt(hovered);
        }
        if (open)
            ImGui::TreePushOverrideID(itemId);
        const std::string whole = under == nullptr ? shown : std::string(shown) + " (" + under + ")";
        IMGUI_TEST_ENGINE_ITEM_INFO(itemId, whole.c_str(), g.LastItemData.StatusFlags | ImGuiItemStatusFlags_Openable | (open ? ImGuiItemStatusFlags_Opened : 0));
        return open;
    }

    bool disclosureOpen(const char* id)
    {
        return ImGui::GetStateStorage()->GetInt(ImGui::GetID(id), 0) != 0;
    }

    static bool checkboxOn(const char* label, bool* value, float lineH, ImVec2 reach)
    {
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        if (window->SkipItems)
            return false;
        ImGuiContext&     g        = *GImGui;
        const ImGuiID     id       = window->GetID(label);
        const char*       labelEnd = ImGui::FindRenderedTextEnd(label);
        const ImVec2      textSize = ImGui::CalcTextSize(label, labelEnd, false);
        const float       side     = px(Size::box);
        const float       gap      = px(Size::gap);
        const ImVec2      pos      = window->DC.CursorPos;
        const ImRect      total(pos, ImVec2(pos.x + side + (textSize.x > 0.0f ? gap + textSize.x : 0.0f), pos.y + lineH));
        const ImRect      hit(ImVec2(total.Min.x, total.Min.y - reach.y), ImVec2(std::max(total.Max.x, pos.x + reach.x), total.Max.y + reach.y));
        ImGui::ItemSize(total, (lineH - g.FontSize) * 0.5f);
        if (!ImGui::ItemAdd(hit, id))
        {
            IMGUI_TEST_ENGINE_ITEM_INFO(id, label, g.LastItemData.StatusFlags | ImGuiItemStatusFlags_Checkable | (*value ? ImGuiItemStatusFlags_Checked : 0));
            return false;
        }
        bool       hovered = false;
        bool       held    = false;
        const bool pressed = ImGui::ButtonBehavior(hit, id, &hovered, &held);
        if (pressed)
        {
            *value = !*value;
            ImGui::MarkItemEdited(id);
        }

        const OverlayPalette& p     = palette();
        const float           on    = eased(id, "on", *value);
        const float           hover = eased(id, "hover", hovered);
        const ImRect          box(ImVec2(pos.x, pos.y + (lineH - side) * 0.5f), ImVec2(pos.x + side, pos.y + (lineH + side) * 0.5f));
        const float           rounding = px(Size::radius);
        ImVec4                fill     = mix(mix(p.control, mix(p.control, p.accent, 0.14f), hover), mix(p.accent, p.bright, 0.12f * hover), on);
        if (held && hovered)
            fill = mix(fill, p.bar, 0.2f);
        ImGui::RenderNavCursor(total, id);
        window->DrawList->AddRectFilled(box.Min, box.Max, u32(fill), rounding);
        if (on < 1.0f)
            window->DrawList->AddRect(box.Min, box.Max, u32(withAlpha(mix(p.edge, p.accent, 0.6f * hover), 1.0f - on)), rounding, 1.0f);
        if (on > 0.0f)
        {
            const float pad = side * 0.2f;
            ImGui::RenderCheckMark(window->DrawList, ImVec2(box.Min.x + pad, box.Min.y + pad), u32(withAlpha(p.panel, on)), side - pad * 2.0f);
        }
        if (textSize.x > 0.0f)
            ImGui::RenderText(ImVec2(box.Max.x + gap, pos.y + (lineH - g.FontSize) * 0.5f), label, labelEnd, false);
        pointAt(hovered);
        IMGUI_TEST_ENGINE_ITEM_INFO(id, label, g.LastItemData.StatusFlags | ImGuiItemStatusFlags_Checkable | (*value ? ImGuiItemStatusFlags_Checked : 0));
        return pressed;
    }

    bool checkbox(const char* label, bool* value)
    {
        return checkboxOn(label, value, px(Size::control), ImVec2(0.0f, 0.0f));
    }

    bool menuCheckbox(const char* label, bool* value)
    {
        return checkboxOn(label, value, ImGui::GetFontSize(), ImVec2(ImGui::GetContentRegionAvail().x, ImGui::GetStyle().ItemSpacing.y * 0.5f));
    }

    bool slider(const char* label, ImGuiDataType type, void* value, const void* lowest, const void* highest, const char* format, ImGuiSliderFlags flags,
                float designHeight)
    {
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        if (window->SkipItems)
            return false;
        ImGuiContext& g     = *GImGui;
        const ImGuiID id    = window->GetID(label);
        const float   width = ImGui::CalcItemWidth();
        const float   lineH = px(designHeight);
        const ImVec2  pos   = window->DC.CursorPos;
        const ImRect  frame(pos, ImVec2(pos.x + width, pos.y + lineH));
        const bool    typingAllowed = (flags & ImGuiSliderFlags_NoInput) == 0;
        lastSlider                  = {id, typingAllowed, label};
        ImGui::ItemSize(frame, (lineH - g.FontSize) * 0.5f);
        if (!ImGui::ItemAdd(frame, id, &frame, typingAllowed ? ImGuiItemFlags_Inputable : 0))
        {
            IMGUI_TEST_ENGINE_ITEM_INFO(id, label, g.LastItemData.StatusFlags | (typingAllowed ? ImGuiItemStatusFlags_Inputable : 0));
            return false;
        }
        if (format == nullptr)
            format = ImGui::DataTypeGetInfo(type)->PrintFmt;

        const bool hovered = ImGui::ItemHoverable(frame, id, g.LastItemData.ItemFlags);
        bool       typing  = typingAllowed && ImGui::TempInputIsActive(id);
        if (!typing)
        {
            const bool clicked    = hovered && ImGui::IsMouseClicked(0, ImGuiInputFlags_None, id);
            const bool makeActive = clicked || g.NavActivateId == id;
            if (makeActive && clicked)
                ImGui::SetKeyOwner(ImGuiKey_MouseLeft, id);
            if (makeActive && typingAllowed && ((clicked && g.IO.KeyCtrl) || (g.NavActivateId == id && (g.NavActivateFlags & ImGuiActivateFlags_PreferInput))))
                typing = true;
            if (makeActive && !typing)
            {
                ImGui::SetActiveID(id, window);
                ImGui::SetFocusID(id, window);
                ImGui::FocusWindow(window);
                g.ActiveIdUsingNavDirMask |= (1 << ImGuiDir_Left) | (1 << ImGuiDir_Right);
            }
        }

        const OverlayPalette& p = palette();
        if (typing)
        {
            const bool clamp = (flags & ImGuiSliderFlags_ClampOnInput) != 0;
            ImGui::PushStyleColor(ImGuiCol_FrameBg, p.row);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, px(Size::radius));
            const bool changed = ImGui::TempInputScalar(frame, id, label, type, value, format, clamp ? lowest : nullptr, clamp ? highest : nullptr);
            ImGui::PopStyleVar();
            ImGui::PopStyleColor();
            window->DrawList->AddRect(frame.Min, frame.Max, u32(p.accent), px(Size::radius), 1.0f);
            return changed;
        }

        ImRect     grab;
        const bool changed = ImGui::SliderBehavior(frame, id, type, value, lowest, highest, format, flags, &grab);
        if (changed)
            ImGui::MarkItemEdited(id);

        const bool  active = g.ActiveId == id;
        const float hover  = eased(id, "hover", hovered || active);
        const float centreY = frame.GetCenter().y;
        const float track   = px(Size::track);
        if (grab.Max.x > grab.Min.x)
        {
            const float left  = frame.Min.x + 2.0f;
            const float right = frame.Max.x - 2.0f;
            const float knobX = grab.GetCenter().x;
            const float knobR = px(Size::knob) * 0.5f;
            window->DrawList->AddRectFilled(ImVec2(left - track * 0.5f, centreY - track * 0.5f), ImVec2(right + track * 0.5f, centreY + track * 0.5f),
                                            u32(mix(p.control, p.edge, 0.6f + 0.4f * hover)), track * 0.5f);
            window->DrawList->AddRectFilled(ImVec2(left - track * 0.5f, centreY - track * 0.5f), ImVec2(knobX, centreY + track * 0.5f), u32(p.accent), track * 0.5f);
            if (hover > 0.0f)
                window->DrawList->AddCircleFilled(ImVec2(knobX, centreY), knobR + px(5.0f) * hover, u32(withAlpha(p.accent, 0.18f * hover)));
            window->DrawList->AddCircleFilled(ImVec2(knobX, centreY), knobR, u32(active ? mix(p.accent, p.bright, 0.35f) : p.accent));
        }
        ImGui::RenderNavCursor(frame, id);
        pointAt(hovered);
        IMGUI_TEST_ENGINE_ITEM_INFO(id, label, g.LastItemData.StatusFlags | (typingAllowed ? ImGuiItemStatusFlags_Inputable : 0));
        return changed;
    }

    bool sliderFloat(const char* label, float* value, float lowest, float highest, const char* format, ImGuiSliderFlags flags)
    {
        return slider(label, ImGuiDataType_Float, value, &lowest, &highest, format, flags, Size::inRow);
    }

    bool sliderInt(const char* label, int* value, int lowest, int highest, ImGuiSliderFlags flags)
    {
        return slider(label, ImGuiDataType_S32, value, &lowest, &highest, "%d", flags, Size::inRow);
    }

    bool parameterSlider(const char* label, ImGuiDataType type, void* value, int components, const void* lowest, const void* highest, const char* format)
    {
        const float  gap      = px(Size::gap);
        const size_t typeSize = ImGui::DataTypeGetInfo(type)->Size;
        if (format == nullptr)
            format = ImGui::DataTypeGetInfo(type)->PrintFmt;
        const auto valuesOf = [&]
        {
            std::string values;
            for (int i = 0; i < std::max(1, components); i++)
            {
                char part[64];
                ImGui::DataTypeFormatString(part, sizeof(part), type, static_cast<const char*>(value) + static_cast<size_t>(i) * typeSize, format);
                values += (i > 0 ? ", " : "") + std::string(part);
            }
            return values;
        };
        const ImVec2 at      = ImGui::GetCursorScreenPos();
        const float  lineH   = px(Size::inRow);
        const float  sliderW = ImGui::GetContentRegionAvail().x;
        const float  right   = at.x + sliderW;
        const float  valueW  = std::min(std::max(px(Size::valueColumn), ImGui::CalcTextSize(valuesOf().c_str()).x), (right - at.x) * 0.6f);
        bool         changed = false;
        drawParameterName(label, at, right - valueW - resetMarkRoom() - at.x, lineH);
        ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + lineH));
        if (components <= 1)
        {
            ImGui::SetNextItemWidth(sliderW);
            changed = slider(label, type, value, lowest, highest, format, 0, Size::inRow);
        }
        else
        {
            ImGui::PushID(label);
            const float partW = (sliderW - gap * static_cast<float>(components - 1)) / static_cast<float>(components);
            for (int i = 0; i < components; i++)
            {
                ImGui::PushID(i);
                if (i > 0)
                    ImGui::SameLine(0.0f, gap);
                if (i == 0)
                    UiMap::nameNextItem(label);
                ImGui::SetNextItemWidth(partW);
                changed |= slider("", type, static_cast<char*>(value) + static_cast<size_t>(i) * typeSize, lowest, highest, format, 0, Size::inRow);
                ImGui::PopID();
            }
            ImGui::PopID();
        }
        const bool typable = components <= 1 && lastSliderTypable();
        ImGui::SetCursorScreenPos(ImVec2(right - valueW, at.y));
        parameterValue(valuesOf().c_str(), valueW, typable, Size::inRow);
        return changed;
    }

    bool parameterChoice(const char* label, int* value, const std::vector<std::string>& items)
    {
        const float right = parameterName(label);
        const float width = std::min(px(220.0f), std::max(px(60.0f), right - ImGui::GetCursorScreenPos().x));
        bool        changed = false;
        placeBefore(right, width);
        const bool known = *value >= 0 && static_cast<size_t>(*value) < items.size();
        if (beginCombo(label, known ? items[static_cast<size_t>(*value)].c_str() : "", width))
        {
            for (size_t i = 0; i < items.size(); i++)
                if (option(items[i].c_str(), static_cast<int>(i) == *value) && static_cast<int>(i) != *value)
                {
                    *value  = static_cast<int>(i);
                    changed = true;
                }
            endCombo();
        }
        return changed;
    }

    bool parameterSwitch(const char* label, bool* value)
    {
        const float right = parameterName(label);
        placeBefore(right, px(Size::switchWidth));
        ImGui::PushID(label);
        UiMap::nameNextItem(label);
        const bool changed = toggle("", value);
        ImGui::PopID();
        return changed;
    }

    bool parameterSegments(const char* label, int* value, const std::vector<std::string>& items)
    {
        const float gap  = px(Size::gap);
        const float room = ImGui::GetContentRegionAvail().x - px(Size::nameColumn);
        float       need = gap * static_cast<float>(items.empty() ? 0 : items.size() - 1);
        for (const std::string& item : items)
            need += buttonWidth(item.c_str(), Kind::Quiet);
        if (items.empty() || items.size() > 4 || need > room)
            return parameterChoice(label, value, items);
        const float right = parameterName(label);
        placeBefore(right, need);
        bool changed = false;
        ImGui::PushID(label);
        for (size_t i = 0; i < items.size(); i++)
        {
            if (i > 0)
                ImGui::SameLine(0.0f, gap);
            if (tab(items[i].c_str(), static_cast<int>(i) == *value) && static_cast<int>(i) != *value)
            {
                *value  = static_cast<int>(i);
                changed = true;
            }
        }
        ImGui::PopID();
        return changed;
    }

    namespace
    {
        std::string hexOf(const float* colour)
        {
            const auto byte = [](float c) { return static_cast<int>(std::lround(std::clamp(c, 0.0f, 1.0f) * 255.0f)); };
            char       hex[8];
            std::snprintf(hex, sizeof(hex), "#%02X%02X%02X", byte(colour[0]), byte(colour[1]), byte(colour[2]));
            return hex;
        }

        bool colourPicker(float* colour, int components)
        {
            const ImGuiColorEditFlags flags = ImGuiColorEditFlags_DisplayHex | ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_PickerHueBar;
            ImGui::SetNextItemWidth(px(200.0f));
            return components >= 4 ? ImGui::ColorPicker4("##picker", colour, flags | ImGuiColorEditFlags_AlphaBar) : ImGui::ColorPicker3("##picker", colour, flags);
        }
    }

    bool colourChoice(const char* label, float (&colour)[3], float width)
    {
        const ImVec4 swatch(colour[0], colour[1], colour[2], 1.0f);
        if (!beginCombo(label, hexOf(colour).c_str(), width, &swatch))
            return false;
        const bool changed = colourPicker(colour, 3);
        endCombo();
        return changed;
    }

    bool parameterColour(const char* label, float* colour, int components)
    {
        const float gap    = px(Size::gap);
        const float side   = px(Size::box);
        const float lineH  = px(Size::control);
        const float valueW = px(Size::valueColumn);
        const float right  = parameterName(label);
        placeBefore(right - valueW - gap, side);
        const ImVec2 at      = ImGui::GetCursorScreenPos();
        const bool   pressed = ImGui::InvisibleButton(label, ImVec2(side, lineH));
        const bool   hovered = ImGui::IsItemHovered();
        ImDrawList*  list    = ImGui::GetWindowDrawList();
        const ImVec2 min(at.x, at.y + (lineH - side) * 0.5f);
        const ImVec2 max(at.x + side, min.y + side);
        list->AddRectFilled(min, max, ImGui::ColorConvertFloat4ToU32(ImVec4(colour[0], colour[1], colour[2], 1.0f)), px(Size::radius));
        list->AddRect(min, max, u32(hovered ? palette().accent : palette().edge), px(Size::radius), 1.0f);
        pointAt(hovered);
        bool changed = false;
        ImGui::PushID(label);
        if (pressed)
            ImGui::OpenPopup("##colour");
        if (beginPopup("##colour"))
        {
            changed = colourPicker(colour, components);
            endPopup();
        }
        ImGui::PopID();
        ImGui::SameLine(0.0f, gap);
        parameterValue(hexOf(colour).c_str(), valueW, false);
        return changed;
    }

    bool parameterNameWasCut()
    {
        return nameWasCut;
    }

    bool beginCombo(const char* label, const char* preview, float width, const ImVec4* swatch)
    {
        const OverlayPalette& p      = palette();
        const float           w      = width > 0.0f ? width : ImGui::CalcItemWidth();
        const ImVec2          at     = ImGui::GetCursorScreenPos();
        const float           h      = px(Size::control);
        ImDrawList*           list   = ImGui::GetWindowDrawList();
        const std::string     hidden = std::string(label).rfind("##", 0) == 0 ? std::string(label) : "##" + std::string(label);
        const bool            hovered = ImGui::IsMouseHoveringRect(at, ImVec2(at.x + w, at.y + h)) && ImGui::IsWindowHovered();
        const ImGuiID         id      = ImGui::GetID(hidden.c_str());

        ImGui::PushStyleColor(ImGuiCol_FrameBg, p.row);
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, mix(p.row, p.accent, 0.08f));
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive, mix(p.row, p.accent, 0.12f));
        ImGui::PushStyleColor(ImGuiCol_Border, mix(p.edge, p.accent, 0.45f * easedSoFar(id, "hover")));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(px(12.0f), paddingFor(Size::control)));
        pushPopupPadding();
        ImGui::SetNextItemWidth(w);
        UiMap::nameNextItem(label);
        const bool open = ImGui::BeginCombo(hidden.c_str(), "", ImGuiComboFlags_NoArrowButton | ImGuiComboFlags_HeightLarge);
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(4);
        if (open)
        {
            popupShadow();
            pushMenuSpacing();
        }

        const float chevron = px(14.0f);
        const float box     = px(Size::box);
        const float textX   = at.x + px(12.0f) + (swatch ? box + px(Size::gap) : 0.0f);
        const float textMax = at.x + w - px(12.0f) - chevron - px(6.0f);
        const float textY   = at.y + (h - ImGui::GetFontSize()) * 0.5f;
        if (swatch)
        {
            const ImVec2 from(at.x + px(12.0f), at.y + (h - box) * 0.5f);
            list->AddRectFilled(from, ImVec2(from.x + box, from.y + box), u32(*swatch), px(Size::radius));
            list->AddRect(from, ImVec2(from.x + box, from.y + box), u32(p.edge), px(Size::radius), 1.0f);
        }
        if (preview != nullptr && *preview != '\0')
            ImGui::RenderTextEllipsis(list, ImVec2(textX, textY), ImVec2(textMax, textY + ImGui::GetFontSize()), textMax, preview, nullptr, nullptr);
        drawChevron(list, ImVec2(at.x + w - px(12.0f) - chevron * 0.5f, at.y + h * 0.5f), chevron, open ? 1.0f : 0.95f, u32(p.muted));
        if (!open)
        {
            eased(id, "hover", hovered);
            pointAt(hovered);
        }
        return open;
    }

    void endCombo()
    {
        ImGui::PopStyleVar();
        ImGui::EndCombo();
    }

    void pushMenuSpacing()
    {
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, px(Size::control) - ImGui::GetFontSize()));
    }

    void menuSeparator()
    {
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float  w  = ImGui::GetContentRegionAvail().x;
        ImGui::GetWindowDrawList()->AddLine(ImVec2(at.x - px(4.0f), at.y), ImVec2(at.x + w + px(4.0f), at.y), u32(palette().chipEdge), px(1.0f));
        ImGui::Dummy(ImVec2(0.0f, 0.0f));
    }

    void popupTitle(const char* text)
    {
        ImGui::PushFont(fonts().bold, FontSize::body);
        ImGui::TextUnformatted(text);
        ImGui::PopFont();
    }

    void errorText(const char* text)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, palette().bad);
        ImGui::TextWrapped("%s", text);
        ImGui::PopStyleColor();
    }

    void sliderRowBegin(const char* text, const char* value)
    {
        panelRow(Size::tallRow, Size::tallRow);
        const ImVec2 at    = ImGui::GetCursorScreenPos();
        const float  lineH = px(Size::inRow);
        const float  width = ImGui::GetContentRegionAvail().x;
        const float  room  = width - std::max(px(Size::valueColumn), ImGui::CalcTextSize(value).x) - resetMarkRoom();
        sliderRowAt        = at;
        sliderRowWidth     = width;
        drawParameterName(text, at, room, lineH);
        ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + lineH));
        ImGui::SetNextItemWidth(width);
    }

    void sliderRowEnd(const char* value)
    {
        const float  width   = std::max(px(Size::valueColumn), ImGui::CalcTextSize(value).x);
        const bool   typable = lastSliderTypable();
        ImGui::SetCursorScreenPos(ImVec2(sliderRowAt.x + sliderRowWidth - width, sliderRowAt.y));
        parameterValue(value, width, typable, Size::inRow);
    }

    void noteBox(const char* text, const ImVec4& ink)
    {
        const ImVec2 at   = ImGui::GetCursorScreenPos();
        const float  w    = ImGui::GetContentRegionAvail().x;
        const float  padX = px(12.0f);
        const float  padY = px(Size::gap);
        const ImVec2 size = ImGui::CalcTextSize(text, nullptr, false, w - 2.0f * padX);
        ImGui::GetWindowDrawList()->AddRectFilled(at, ImVec2(at.x + w, at.y + size.y + 2.0f * padY), u32(mix(palette().row, ink, 0.12f)), px(Size::radius));
        ImGui::SetCursorScreenPos(ImVec2(at.x + padX, at.y + padY));
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + w - 2.0f * padX);
        ImGui::PushStyleColor(ImGuiCol_Text, ink);
        ImGui::TextUnformatted(text);
        ImGui::PopStyleColor();
        ImGui::PopTextWrapPos();
        ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + size.y + 2.0f * padY));
        ImGui::Dummy(ImVec2(w, 0.0f));
    }

    void rightAlign(float width)
    {
        const float avail = ImGui::GetContentRegionAvail().x;
        if (avail > width)
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - width);
    }

    std::string elideStart(const std::string& text, float room)
    {
        return vkBasalt::elideStart(text, room, [](const std::string& shown) { return ImGui::CalcTextSize(shown.c_str()).x; });
    }

    float textWithin(const ImVec2& at, float to, const std::string& words, const ImVec4& ink, float fontSize, ImFont* font)
    {
        if (words.empty() || to <= at.x)
            return at.x;
        ImGui::PushFont(font, fontSize);
        const ImVec2 size = ImGui::GetFont()->CalcTextSizeA(ImGui::GetFontSize(), FLT_MAX, 0.0f, words.c_str());
        const bool   fits = at.x + size.x <= to + 0.5f;
        const ImVec2 end(fits ? at.x + size.x : to, at.y + size.y);
        ImGui::PushStyleColor(ImGuiCol_Text, ink);
        if (fits)
            ImGui::GetWindowDrawList()->AddText(at, u32(ink), words.c_str());
        else
            ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), at, end, end.x, words.c_str(), nullptr, &size);
        ImGui::PopStyleColor();
        ImGui::PopFont();
        UiMap::addText(words.c_str(), at, end);
        return end.x;
    }

    void pushPopupPadding()
    {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(12.0f), px(10.0f)));
    }

    bool beginPopup(const char* id)
    {
        pushPopupPadding();
        const bool open = ImGui::BeginPopup(id);
        ImGui::PopStyleVar();
        if (open)
        {
            popupShadow();
            pushMenuSpacing();
        }
        return open;
    }

    bool beginContextMenu(const char* id)
    {
        pushPopupPadding();
        const bool open = ImGui::BeginPopupContextItem(id);
        ImGui::PopStyleVar();
        if (open)
        {
            popupShadow();
            pushMenuSpacing();
        }
        return open;
    }

    bool beginSubmenu(const char* label)
    {
        pushPopupPadding();
        const bool open = ImGui::BeginMenu(label);
        ImGui::PopStyleVar();
        if (open)
            popupShadow();
        return open;
    }

    void endSubmenu()
    {
        ImGui::EndMenu();
    }

    void endPopup()
    {
        ImGui::PopStyleVar();
        ImGui::EndPopup();
    }

    bool option(const char* label, bool selected, bool enabled, const ImVec4* ink)
    {
        const OverlayPalette& p       = palette();
        const ImGuiStyle&     style   = ImGui::GetStyle();
        const ImVec2          at      = ImGui::GetCursorScreenPos();
        const float           half    = style.ItemSpacing.y * 0.5f;
        const ImVec2          from(at.x - px(4.0f), at.y - half);
        const ImVec2          to(at.x + ImGui::GetContentRegionAvail().x + px(4.0f), at.y + ImGui::GetFontSize() + half);
        const ImGuiID         id      = ImGui::GetID(label);
        const bool            hovered = enabled && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(from, to);
        const float           hover   = eased(id, "hover", hovered);
        const float           chosen  = eased(id, "selected", selected);
        if (hover > 0.0f || chosen > 0.0f)
            ImGui::GetWindowDrawList()->AddRectFilled(from, to, u32(mix(withAlpha(p.tint, chosen), mix(p.control, p.accent, 0.14f), hover)), px(Size::radius));
        const ImVec4 none(0.0f, 0.0f, 0.0f, 0.0f);
        ImGui::PushStyleColor(ImGuiCol_Header, none);
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, none);
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, none);
        if (ink != nullptr)
            ImGui::PushStyleColor(ImGuiCol_Text, *ink);
        ImGui::BeginDisabled(!enabled);
        const bool picked = ImGui::Selectable(label, selected);
        ImGui::EndDisabled();
        ImGui::PopStyleColor(ink != nullptr ? 4 : 3);
        pointAt(hovered);
        return picked;
    }

    bool moreButton(const char* label, float width, bool menuOpen)
    {
        const ImVec2 at = ImGui::GetCursorScreenPos();
        if (menuOpen)
            ImGui::GetWindowDrawList()->AddRectFilled(at, ImVec2(at.x + width, at.y + px(Size::inRow)), u32(palette().tint), px(Size::radius));
        const bool pressed = kitButton(label, Kind::Quiet, width, Size::inRow, 10.0f, nullptr, false);
        const ImVec2 min    = ImGui::GetItemRectMin();
        const ImVec2 max    = ImGui::GetItemRectMax();
        const ImVec2 centre((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
        const float  step   = px(5.0f);
        for (int i = -1; i <= 1; i++)
            ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(centre.x + step * static_cast<float>(i), centre.y), px(1.6f), u32(palette().text));
        return pressed;
    }

    void sectionLabel(const char* text, const char* scope, const char* tooltip)
    {
        sectionLabel(text);
        ImGui::SetItemTooltip("%s", tooltip);
        ImGui::SameLine();
        ImGui::PushFont(nullptr, FontSize::label);
        ImGui::TextColored(palette().faint, "%s", scope);
        ImGui::PopFont();
        ImGui::SetItemTooltip("%s", tooltip);
    }

    void groupGap()
    {
        ImGui::Dummy(ImVec2(0.0f, px(Size::gap)));
    }

    void popupShadow()
    {
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        const ImRect box    = window->Rect();
        const float  reach  = px(14.0f);
        const float  drop   = px(6.0f);
        window->DrawList->PushClipRect(ImVec2(box.Min.x - reach, box.Min.y - reach), ImVec2(box.Max.x + reach, box.Max.y + reach + drop), false);
        for (int i = 1; i <= 7; i++)
        {
            const float grow = px(2.0f) * static_cast<float>(i);
            window->DrawList->AddRect(ImVec2(box.Min.x - grow, box.Min.y - grow + drop * 0.5f), ImVec2(box.Max.x + grow, box.Max.y + grow + drop),
                                      u32(ImVec4(0.0f, 0.0f, 0.0f, 0.10f * (1.0f - static_cast<float>(i) / 8.0f))), px(6.0f) + grow, px(2.0f));
        }
        window->DrawList->PopClipRect();
    }

    bool textField(const char* label, char* buffer, size_t size, const char* hint, float width, ImGuiInputTextFlags flags)
    {
        return fieldLook(label, width, [&] { return ImGui::InputTextWithHint("", hint, buffer, size, flags); });
    }

    bool intField(const char* label, int* value, int lowest, int highest)
    {
        bool changed = false;
        ImGui::PushID(label);
        ImGui::BeginDisabled(*value <= lowest);
        if (button("-", Kind::Secondary, px(Size::control)))
        {
            *value  = std::max(lowest, *value - 1);
            changed = true;
        }
        ImGui::EndDisabled();
        ImGui::PopID();
        ImGui::SameLine();
        if (fieldLook(label, px(52.0f), [&] { return ImGui::InputInt("", value, 0, 0); }))
            changed = true;
        ImGui::SameLine();
        ImGui::PushID(label);
        ImGui::BeginDisabled(*value >= highest);
        if (button("+", Kind::Secondary, px(Size::control)))
        {
            *value  = std::min(highest, *value + 1);
            changed = true;
        }
        ImGui::EndDisabled();
        ImGui::PopID();
        *value = std::clamp(*value, lowest, highest);
        return changed;
    }

    void heading(const char* text)
    {
        ImGui::PushFont(fonts().heading, FontSize::heading);
        const ImVec2 size  = ImGui::CalcTextSize(text);
        const ImVec2 at    = ImGui::GetCursorScreenPos();
        const float  lineH = px(Size::control);
        ImGui::GetWindowDrawList()->AddText(ImVec2(at.x, at.y + (lineH - ImGui::GetFontSize()) * 0.5f), u32(palette().text), text);
        ImGui::PopFont();
        ImGui::ItemSize(ImVec2(size.x, lineH), paddingFor(Size::control));
        ImGui::ItemAdd(ImRect(at, ImVec2(at.x + size.x, at.y + lineH)), 0);
    }

    void sectionLabel(const char* text)
    {
        ImGui::PushFont(fonts().bold, FontSize::label);
        ImGui::TextColored(palette().muted, "%s", text);
        ImGui::PopFont();
    }

    void label(const char* text)
    {
        const ImVec2 at = ImGui::GetCursorScreenPos();
        ImGui::AlignTextToFramePadding();
        ImGui::PushStyleColor(ImGuiCol_Text, palette().secondary);
        ImGui::TextUnformatted(text);
        ImGui::PopStyleColor();
        lastName = {ImVec2(ImGui::GetItemRectMax().x, at.y), px(Size::control)};
    }

    void note(const char* text)
    {
        ImGui::PushFont(nullptr, FontSize::small);
        ImGui::PushStyleColor(ImGuiCol_Text, palette().muted);
        ImGui::TextWrapped("%s", text);
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }

    void rowNote(const char* text, const ImVec4& ink)
    {
        if (panelDepth == 0)
            throw std::logic_error("a row's note outside a panel");
        Panel&       p  = panels[panelDepth - 1];
        const ImVec2 at = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(ImVec2(at.x, std::max(at.y, p.contentBottom)));
        ImGui::PushFont(nullptr, FontSize::small);
        ImGui::PushStyleColor(ImGuiCol_Text, ink);
        ImGui::TextWrapped("%s", text);
        ImGui::PopStyleColor();
        ImGui::PopFont();
        p.rowBottom = ImGui::GetItemRectMax().y + px(Size::gap);
    }

    void notef(const char* format, ...)
    {
        char    text[1024];
        va_list args;
        va_start(args, format);
        std::vsnprintf(text, sizeof(text), format, args);
        va_end(args);
        note(text);
    }

    namespace
    {
        struct BadgeMetrics
        {
            float height;
            float padIcon;
            float pad;
            float icon;
            float gap;
            float fontSize;
        };

        BadgeMetrics badgeMetrics(bool inRow)
        {
            if (inRow)
                return {px(Size::rowBadge), px(5.0f), px(7.0f), px(11.0f), px(4.0f), FontSize::caption};
            return {px(Size::badge), px(7.0f), px(9.0f), px(13.0f), px(5.0f), FontSize::small};
        }

        void paintBadge(const Badge& shown, const ImRect& pill, const BadgeMetrics& m)
        {
            const ImVec4 ink  = toneInk(shown.tone, palette());
            ImDrawList*  list = ImGui::GetWindowDrawList();
            list->AddRectFilled(pill.Min, pill.Max, u32(withAlpha(ink, badgeTint)), px(Size::radius));
            float x = pill.Min.x + (shown.icon ? m.padIcon : m.pad);
            if (shown.icon)
            {
                drawIcon(list, *shown.icon, ImVec2(x, pill.Min.y + (m.height - m.icon) * 0.5f), m.icon, u32(ink));
                x += m.icon + m.gap;
            }
            ImGui::PushFont(fonts().bold, m.fontSize);
            list->AddText(ImVec2(x, pill.Min.y + (m.height - ImGui::GetFontSize()) * 0.5f), u32(badgeTextInk(shown.tone, palette())), shown.text.c_str());
            ImGui::PopFont();
        }

        ImRect drawBadge(const Badge& shown, bool inRow)
        {
            const BadgeMetrics m     = badgeMetrics(inRow);
            const float        w     = badgeWidth(shown, inRow);
            const float        lineH = px(Size::control);
            const ImVec2       at    = ImGui::GetCursorScreenPos();
            paintBadge(shown, ImRect(ImVec2(at.x, at.y + (lineH - m.height) * 0.5f), ImVec2(at.x + w, at.y + (lineH + m.height) * 0.5f)), m);
            ImGui::ItemSize(ImVec2(w, lineH), paddingFor(Size::control));
            return ImRect(at, ImVec2(at.x + w, at.y + lineH));
        }

        void nextLaunchHere(const char* what, const Badge& shown)
        {
            const ImRect      box  = drawBadge(shown, true);
            const std::string name = std::string(what) + " next launch";
            const ImGuiID     id   = ImGui::GetID(name.c_str());
            UiMap::nameNextItem(name.c_str());
            const bool visible = ImGui::ItemAdd(box, id, nullptr, ImGuiItemFlags_NoNav);
            UiMap::markChecked(id, true);
            if (visible)
                ImGui::SetItemTooltip("Saved: this run keeps the value it started with");
        }
    }

    size_t badgesBeside(const std::vector<StatusBadge>& badges, float keptAtRight)
    {
        const float gap   = ImGui::GetStyle().ItemSpacing.x;
        const float limit = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x - keptAtRight - gap;
        size_t      drawn = 0;
        while (drawn < badges.size() && ImGui::GetItemRectMax().x + gap + badgeWidth(badges[drawn].shown) <= limit)
        {
            ImGui::SameLine();
            badge(badges[drawn].shown, badges[drawn].tip.c_str());
            drawn++;
        }
        return drawn;
    }

    void badgesBelow(const std::vector<StatusBadge>& badges, size_t drawn)
    {
        for (size_t i = drawn; i < badges.size(); i++)
        {
            if (i > drawn)
                ImGui::SameLine();
            badge(badges[i].shown, badges[i].tip.c_str());
        }
    }

    float badgeWidth(const Badge& shown, bool inRow)
    {
        const BadgeMetrics m = badgeMetrics(inRow);
        ImGui::PushFont(fonts().bold, m.fontSize);
        const float text = ImGui::CalcTextSize(shown.text.c_str()).x;
        ImGui::PopFont();
        return (shown.icon ? m.padIcon + m.icon + m.gap : m.pad) + text + m.pad;
    }

    float rowBadgeHeight()
    {
        return badgeMetrics(true).height;
    }

    bool badgeAt(const Badge& shown, const ImVec2& at, const char* id, const char* tip, bool clickable)
    {
        const BadgeMetrics m = badgeMetrics(true);
        const ImRect       pill(at, ImVec2(at.x + badgeWidth(shown, true), at.y + m.height));
        paintBadge(shown, pill, m);
        const ImGuiID itemId = id != nullptr ? ImGui::GetID(id) : 0;
        if (id != nullptr)
            UiMap::nameNextItem(id);
        if (!ImGui::ItemAdd(pill, itemId, nullptr, clickable ? ImGuiItemFlags_None : ImGuiItemFlags_NoNav))
            return false;
        bool pressed = false;
        if (clickable && itemId != 0)
        {
            bool hovered = false;
            bool held    = false;
            pressed      = ImGui::ButtonBehavior(pill, itemId, &hovered, &held);
            if (hovered)
                ImGui::GetWindowDrawList()->AddRect(pill.Min, pill.Max, u32(withAlpha(toneInk(shown.tone, palette()), 0.7f)), px(Size::radius));
            pointAt(hovered);
        }
        if (tip != nullptr && *tip != '\0')
            ImGui::SetItemTooltip("%s", tip);
        return pressed;
    }

    void badge(const Badge& shown, const char* tip, bool inRow, const char* id)
    {
        const ImRect box = drawBadge(shown, inRow);
        if (id != nullptr)
            UiMap::nameNextItem(id);
        ImGui::ItemAdd(box, id != nullptr ? ImGui::GetID(id) : 0, nullptr, ImGuiItemFlags_NoNav);
        if (tip != nullptr && *tip != '\0')
            ImGui::SetItemTooltip("%s", tip);
    }

    float nextLaunchRoom(bool pending)
    {
        const std::optional<Badge> shown = nextLaunchBadge(pending);
        return shown ? px(Size::gap) + badgeWidth(*shown, true) : 0.0f;
    }

    void nextLaunch(const char* what, bool pending)
    {
        const std::optional<Badge> shown = nextLaunchBadge(pending);
        if (!shown)
            return;
        ImGui::SameLine(0.0f, px(Size::gap));
        nextLaunchHere(what, *shown);
    }

    void nextLaunchAtRight(const char* what, bool pending)
    {
        const std::optional<Badge> shown = nextLaunchBadge(pending);
        if (!shown)
            return;
        if (lastSwitch.id != 0 && GImGui->LastItemData.ID == lastSwitch.id)
        {
            const ImVec2 row  = ImGui::GetItemRectMin();
            const ImVec2 back = ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(ImVec2(lastSwitch.left - px(Size::gap) - badgeWidth(*shown, true), row.y));
            nextLaunchHere(what, *shown);
            ImGui::SetCursorScreenPos(back);
            return;
        }
        alignRight(badgeWidth(*shown, true));
        nextLaunchHere(what, *shown);
    }

    void itemDot(Tone tone)
    {
        ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(ImGui::GetItemRectMax().x - px(6.0f), ImGui::GetItemRectMin().y + px(6.0f)), px(3.0f),
                                                    u32(toneInk(tone, palette())));
    }

    void divider()
    {
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        const float  y      = ImGui::GetCursorScreenPos().y;
        window->DrawList->PushClipRect(window->Pos, ImVec2(window->Pos.x + window->Size.x, window->Pos.y + window->Size.y), false);
        window->DrawList->AddLine(ImVec2(window->Pos.x, y), ImVec2(window->Pos.x + window->Size.x, y), u32(palette().line), 1.0f);
        window->DrawList->PopClipRect();
        ImGui::Dummy(ImVec2(0.0f, px(Size::gap) * 0.5f));
    }

    float heightLeftAboveFooter()
    {
        return ImGui::GetCurrentWindow()->ContentRegionRect.Max.y - ImGui::GetCursorScreenPos().y - separatorAndButtonRowHeight();
    }

    void footer()
    {
        const float pinned = ImGui::GetCurrentWindow()->ContentRegionRect.Max.y - separatorAndButtonRowHeight() + ImGui::GetStyle().ItemSpacing.y;
        const ImVec2 below = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(ImVec2(below.x, std::max(pinned, below.y)));
        divider();
        const ImVec2 at = ImGui::GetCursorScreenPos();
        UiMap::nameNextItem("##footer");
        ImGui::ItemAdd(ImRect(at, ImVec2(at.x + ImGui::GetContentRegionAvail().x, at.y + 1.0f)), ImGui::GetID("##footer"));
    }

    namespace
    {
        bool elidedLine(const std::string& text, float fontSize, const ImVec4& ink, float room, float lineH = 0.0f)
        {
            ImGui::PushFont(nullptr, fontSize);
            const ImVec2 size = ImGui::CalcTextSize(text.c_str());
            const float  drop = std::max(lineH - size.y, 0.0f) * 0.5f;
            const ImVec2 at   = ImGui::GetCursorScreenPos();
            const ImRect area(ImVec2(at.x, at.y + drop), ImVec2(at.x + std::min(size.x, room), at.y + drop + size.y));
            ImGui::PopFont();
            textWithin(area.Min, at.x + room, text, ink, fontSize);
            ImGui::ItemSize(ImVec2(area.GetWidth(), std::max(lineH, size.y)));
            ImGui::ItemAdd(area, 0);
            return size.x > room;
        }
    }

    void footerNote(const std::string& text, float keptAtRight)
    {
        const bool  besideButtons = keptAtRight > 0.0f;
        const float room          = ImGui::GetContentRegionAvail().x - (besideButtons ? keptAtRight + px(Size::gap) : 0.0f);
        if (elidedLine(text, FontSize::small, palette().muted, room, besideButtons ? px(Size::control) : 0.0f))
            ImGui::SetItemTooltip("%s", text.c_str());
    }

    void twoLineName(const std::string& title, const std::string& name, const std::string& detail, float keptAtRight)
    {
        const std::string caption = name + detail;
        const std::string shown   = name + " name";
        const float       room    = ImGui::GetContentRegionAvail().x - keptAtRight - px(Size::gap);
        const float       height  = px(Size::control);
        const float       lines   = px(FontSize::body) + ImGui::GetStyle().ItemSpacing.y + px(FontSize::caption);
        const ImVec2      at      = ImGui::GetCursorScreenPos();
        ImGui::BeginGroup();
        ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + std::max(height - lines, 0.0f) * 0.5f));
        elidedLine(title, FontSize::body, palette().text, room);
        nameEndsWithLastItem();
        elidedLine(caption, FontSize::caption, palette().faint, room);
        ImGui::EndGroup();
        UiMap::nameNextItem(shown.c_str());
        ImGui::ItemAdd(ImRect(at, ImVec2(at.x + room, at.y + height)), ImGui::GetID(shown.c_str()));
        ImGui::SetItemTooltip("%s", caption.c_str());
    }

    std::string gamesWords(size_t games)
    {
        return std::to_string(games) + (games == 1 ? " game" : " games");
    }

    void atColumn(float x)
    {
        ImGui::SameLine();
        ImGui::SetCursorPosX(x);
    }

    void alignRight(float width)
    {
        ImGui::SameLine();
        const float avail = ImGui::GetContentRegionAvail().x;
        if (avail > width)
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - width);
    }

    void beginPanel()
    {
        if (panelDepth == panels.size())
            throw std::logic_error("panels nest deeper than the overlay kit allows");
        const ImVec2 at      = ImGui::GetCursorScreenPos();
        panels[panelDepth++] = {at, ImGui::GetContentRegionAvail().x, at.y, at.y, 0};
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
        ImGui::BeginGroup();
    }

    void panelRow(float designHeight, float contentHeight)
    {
        if (panelDepth == 0)
            throw std::logic_error("a panel row outside a panel");
        Panel&      p   = panels[panelDepth - 1];
        const float top = std::max(ImGui::GetCursorScreenPos().y, p.rowBottom);
        if (p.rows > 0)
            ImGui::GetWindowDrawList()->AddLine(ImVec2(p.start.x, top), ImVec2(p.start.x + p.width, top), u32(palette().hairline), 1.0f);
        p.rows++;
        p.rowBottom                = top + px(designHeight);
        p.contentBottom            = top + (px(designHeight) + px(contentHeight)) * 0.5f;
        const ImGuiWindow* window = ImGui::GetCurrentWindow();
        ImGui::SetCursorScreenPos(ImVec2(window->Pos.x + window->DC.Indent.x + window->DC.ColumnsOffset.x, top + std::max(0.0f, px(designHeight) - px(contentHeight)) * 0.5f));
    }

    void endPanel()
    {
        if (panelDepth == 0)
            throw std::logic_error("a panel closed that was never opened");
        const Panel& p = panels[--panelDepth];
        if (ImGui::GetCursorScreenPos().y < p.rowBottom)
            ImGui::Dummy(ImVec2(0.0f, p.rowBottom - ImGui::GetCursorScreenPos().y));
        ImGui::EndGroup();
        const float bottom = std::max(ImGui::GetItemRectMax().y, p.rowBottom);
        ImGui::PopStyleVar();
        ImGui::GetWindowDrawList()->AddLine(ImVec2(p.start.x, bottom), ImVec2(p.start.x + p.width, bottom), u32(palette().hairline), 1.0f);
        ImGui::Dummy(ImVec2(0.0f, 0.0f));
    }

    void factRow(const char* label, const char* value, Mark mark, const ImVec4* swatch)
    {
        panelRow(Size::control);
        factCell(label, value, mark, swatch, ImGui::GetContentRegionAvail().x);
    }

    void factCell(const char* label, const char* value, Mark mark, const ImVec4* swatch, float w)
    {
        ImGui::PushFont(nullptr, FontSize::label);
        const OverlayPalette& p      = palette();
        const ImVec2          at     = ImGui::GetCursorScreenPos();
        const float           h      = px(Size::control);
        const float           textY  = at.y + (h - ImGui::GetFontSize()) * 0.5f;
        ImDrawList*           list   = ImGui::GetWindowDrawList();
        float                 x      = at.x;
        const bool            sum    = mark == Mark::Sum;
        const float           tildeW = mark == Mark::Estimated ? ImGui::CalcTextSize("~").x : 0.0f;
        if (swatch != nullptr)
        {
            const float side = px(10.0f);
            list->AddRectFilled(ImVec2(x, at.y + (h - side) * 0.5f), ImVec2(x + side, at.y + (h + side) * 0.5f), u32(*swatch), px(2.0f));
            x += side + px(Size::gap);
        }
        ImGui::PushFont(sum ? fonts().bold : nullptr, FontSize::label);
        const float valueW = ImGui::CalcTextSize(value).x;
        const float valueX = at.x + w - valueW;
        ImGui::PopFont();
        const float labelMax = valueX - tildeW - px(Size::gap);
        ImGui::PushStyleColor(ImGuiCol_Text, sum ? p.text : p.muted);
        ImGui::RenderTextEllipsis(list, ImVec2(x, textY), ImVec2(labelMax, textY + ImGui::GetFontSize()), labelMax, label, nullptr, nullptr);
        ImGui::PopStyleColor();
        if (mark == Mark::Estimated)
            list->AddText(ImVec2(valueX - tildeW, textY), u32(p.warn), "~");
        ImGui::PushFont(sum ? fonts().bold : nullptr, FontSize::label);
        list->AddText(ImVec2(valueX, textY), u32(mark == Mark::Absent ? p.faint : p.text), value);
        ImGui::PopFont();
        ImGui::PopFont();
        ImGui::ItemSize(ImVec2(w, h));
        ImGui::ItemAdd(ImRect(at, ImVec2(at.x + w, at.y + h)), 0);
    }

    void meter(const char* id, const char* label, float fraction, const char* value, float width)
    {
        ImGui::PushFont(nullptr, FontSize::small);
        const OverlayPalette& p      = palette();
        const ImVec2          at     = ImGui::GetCursorScreenPos();
        const float           h      = px(Size::control);
        const float           gap    = px(Size::gap);
        const float           textY  = at.y + (h - ImGui::GetFontSize()) * 0.5f;
        const float           track  = px(6.0f);
        const float           shown  = fraction > 0.0f ? std::min(fraction, 1.0f) : 0.0f;
        ImDrawList*           list   = ImGui::GetWindowDrawList();
        const float           labelW = ImGui::CalcTextSize(label).x;
        const float           valueW = ImGui::CalcTextSize(value).x;
        const float           barL   = at.x + labelW + gap;
        const float           barR   = std::max(barL, at.x + width - valueW - gap);
        const float           barY   = at.y + (h - track) * 0.5f;
        list->AddText(ImVec2(at.x, textY), u32(p.muted), label);
        list->AddRectFilled(ImVec2(barL, barY), ImVec2(barR, barY + track), u32(p.well), track * 0.5f);
        if (shown > 0.0f)
            list->AddRectFilled(ImVec2(barL, barY), ImVec2(barL + (barR - barL) * shown, barY + track), u32(p.accent), track * 0.5f);
        list->AddText(ImVec2(barR + gap, textY), u32(p.text), value);
        ImGui::PopFont();
        ImGui::ItemSize(ImVec2(width, h));
        UiMap::nameNextItem(id);
        ImGui::ItemAdd(ImRect(at, ImVec2(at.x + width, at.y + h)), ImGui::GetID(id));
    }

    void pathStep(const char* id, const char* name, const char* where, bool stressed, bool doubtful, bool first, bool last)
    {
        const OverlayPalette& p      = palette();
        ImDrawList*           list   = ImGui::GetWindowDrawList();
        const ImVec2          at     = ImGui::GetCursorScreenPos();
        const float           width  = ImGui::GetContentRegionAvail().x;
        const float           height = px(Size::inRow);
        const float           dot    = px(4.0f);
        const ImVec2          centre(at.x + px(6.0f), at.y + height * 0.5f);
        const ImVec4&         tone   = doubtful ? p.warn : stressed ? p.accent : p.muted;
        const ImVec2          whereW = ImGui::CalcTextSize(where);
        const float           textY  = at.y + (height - ImGui::GetFontSize()) * 0.5f;
        const float           nameX  = at.x + px(20.0f);
        const float           nameTo = at.x + width - whereW.x - px(Size::gap);
        if (!first)
            list->AddLine(ImVec2(centre.x, at.y), ImVec2(centre.x, centre.y - dot), u32(p.edge), px(1.0f));
        if (!last)
            list->AddLine(ImVec2(centre.x, centre.y + dot), ImVec2(centre.x, at.y + height), u32(p.edge), px(1.0f));
        list->AddCircleFilled(centre, dot, u32(tone));
        ImGui::RenderTextEllipsis(list, ImVec2(nameX, textY), ImVec2(nameTo, textY + ImGui::GetFontSize()), nameTo, name, nullptr, nullptr);
        list->AddText(ImVec2(at.x + width - whereW.x, textY), u32(doubtful ? p.warn : p.muted), where);
        ImGui::ItemSize(ImVec2(width, height));
        UiMap::nameNextItem(id);
        ImGui::ItemAdd(ImRect(at, ImVec2(at.x + width, at.y + height)), ImGui::GetID(id));
    }

    void splitBar(const std::vector<BarPart>& parts)
    {
        const ImVec2 at    = ImGui::GetCursorScreenPos();
        const float  w     = ImGui::GetContentRegionAvail().x;
        const float  h     = px(8.0f);
        const float  gap   = px(2.0f);
        ImDrawList*  list  = ImGui::GetWindowDrawList();
        double       total = 0.0;
        size_t       shown = 0;
        for (const BarPart& part : parts)
            if (part.value > 0.0)
            {
                total += part.value;
                shown++;
            }
        list->AddRectFilled(at, ImVec2(at.x + w, at.y + h), u32(palette().well), h * 0.5f);
        if (shown > 0)
        {
            const float usable = w - gap * static_cast<float>(shown - 1);
            float       x      = at.x;
            size_t      drawn  = 0;
            for (const BarPart& part : parts)
            {
                if (part.value <= 0.0)
                    continue;
                const float          segment = usable * static_cast<float>(part.value / total);
                const ImDrawFlags    corners = (drawn == 0 ? ImDrawFlags_RoundLeft : ImDrawFlags_None) | (drawn + 1 == shown ? ImDrawFlags_RoundRight : ImDrawFlags_None);
                list->AddRectFilled(ImVec2(x, at.y), ImVec2(x + segment, at.y + h), u32(part.colour), corners == ImDrawFlags_None ? 0.0f : h * 0.5f,
                                    corners == ImDrawFlags_None ? ImDrawFlags_RoundNone : corners);
                x += segment + gap;
                drawn++;
            }
        }
        ImGui::ItemSize(ImVec2(w, h));
        ImGui::ItemAdd(ImRect(at, ImVec2(at.x + w, at.y + h)), 0);
    }
}

