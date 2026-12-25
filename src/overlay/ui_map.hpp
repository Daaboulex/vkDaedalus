#pragma once

struct ImGuiContext;
struct ImVec2;

namespace vkBasalt
{
    namespace UiMap
    {
        void enableIfAsked(ImGuiContext* context);
        void beginFrame();
        void endFrame();
        void nameNextItem(const char* label);
        void markChecked(unsigned int id, bool checked);
        void addText(const char* words, const ImVec2& from, const ImVec2& to);
    }
}
