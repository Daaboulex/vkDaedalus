#ifndef FRAME_LAYOUT_HPP_INCLUDED
#define FRAME_LAYOUT_HPP_INCLUDED

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace vkBasalt
{
    struct LayoutRect
    {
        float x = 0.0f;
        float y = 0.0f;
        float w = 0.0f;
        float h = 0.0f;

        float right() const { return x + w; }
        float bottom() const { return y + h; }
    };

    inline float widthOnGrid(float width, float step)
    {
        return std::ceil(width / step - 0.001f) * step;
    }

    struct FrameDesign
    {
        static constexpr float  header         = 48.0f;
        static constexpr float  rail           = 68.0f;
        static constexpr float  page           = 380.0f;
        static constexpr float  width          = rail + page;
        static constexpr float  railItem       = 56.0f;
        static constexpr float  status         = 28.0f;
        static constexpr float  warning        = 26.0f;
        static constexpr float  height         = 640.0f;
        static constexpr float  shareOfDisplay = 0.62f;
        static constexpr size_t mostSections   = 9;
        static constexpr size_t atTheBottom    = 3;
    };

    struct FrameLayout
    {
        float                                            scale = 1.0f;
        LayoutRect                                       display;
        LayoutRect                                       panel;
        LayoutRect                                       header;
        LayoutRect                                       rail;
        LayoutRect                                       status;
        LayoutRect                                       warnings;
        LayoutRect                                       card;
        std::array<LayoutRect, FrameDesign::mostSections> sections;
        size_t                                           sectionCount = 0;
    };

    inline float frameScale(float displayWidth, float displayHeight, float desktopScale)
    {
        const float wanted = desktopScale > 0.0f ? desktopScale : 1.0f;
        const float fits   = std::min(displayWidth * FrameDesign::shareOfDisplay / FrameDesign::width, displayHeight / FrameDesign::height);
        return std::max(0.01f, std::min(wanted, fits));
    }

    inline FrameLayout frameLayout(float displayWidth, float displayHeight, float desktopScale, size_t sectionCount, size_t warningCount)
    {
        using D = FrameDesign;
        FrameLayout layout;
        const float s       = frameScale(displayWidth, displayHeight, desktopScale);
        const float pageX   = D::rail * s;
        const float pageW   = D::page * s;
        const float top     = D::header * s;
        layout.scale        = s;
        layout.sectionCount = std::min(sectionCount, D::mostSections);
        layout.display      = {0.0f, 0.0f, displayWidth, displayHeight};
        layout.panel        = {0.0f, 0.0f, D::width * s, displayHeight};
        layout.header       = {0.0f, 0.0f, D::width * s, top};
        layout.rail         = {0.0f, top, pageX, displayHeight - top};
        layout.status       = {pageX, top, pageW, D::status * s};
        layout.warnings     = {pageX, layout.status.bottom(), pageW, static_cast<float>(warningCount) * D::warning * s};
        layout.card         = {pageX, layout.warnings.bottom(), pageW, displayHeight - layout.warnings.bottom()};

        const float  itemH = D::railItem * s;
        const size_t last  = std::min(D::atTheBottom, layout.sectionCount);
        const size_t first = layout.sectionCount - last;
        for (size_t i = 0; i < first; i++)
            layout.sections[i] = {0.0f, top + static_cast<float>(i) * itemH, pageX, itemH};
        for (size_t i = 0; i < last; i++)
            layout.sections[first + i] = {0.0f, displayHeight - static_cast<float>(last - i) * itemH, pageX, itemH};
        return layout;
    }
}

#endif
