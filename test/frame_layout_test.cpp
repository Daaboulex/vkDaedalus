#include "overlay/frame_layout.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

static int failures = 0;

static void expect(bool condition, const char* what, float width, float height, float scale, size_t sections = 8)
{
    if (condition)
        return;
    std::printf("FAIL: %s (display %.0fx%.0f, desktop scale %.2f, %zu sections)\n", what, width, height, scale, sections);
    failures++;
}

static bool inside(const vkBasalt::LayoutRect& r, const vkBasalt::LayoutRect& display)
{
    const float slack = 0.01f;
    return r.w >= 0.0f && r.h >= 0.0f && r.x >= display.x - slack && r.y >= display.y - slack && r.right() <= display.right() + slack
           && r.bottom() <= display.bottom() + slack;
}

static bool apart(const vkBasalt::LayoutRect& a, const vkBasalt::LayoutRect& b)
{
    const float slack = 0.01f;
    return a.right() <= b.x + slack || b.right() <= a.x + slack || a.bottom() <= b.y + slack || b.bottom() <= a.y + slack;
}

int main()
{
    using namespace vkBasalt;
    const std::vector<std::pair<float, float>> displays = {{1280, 720}, {1920, 1080}, {2560, 1440}, {3840, 2160}, {800, 600},  {1024, 768}, {3440, 1440},
                                                           {1280, 1024}, {640, 360},   {1280, 800},  {1366, 768},  {5120, 1440}, {2560, 1600}, {1080, 1920},
                                                           {720, 1280},  {1600, 900},  {960, 720},   {1152, 864}};
    const std::vector<float> scales = {1.0f, 1.25f, 1.5f, 2.0f, 3.0f, 0.5f, 0.0f, -1.0f, NAN};

    for (const auto& [w, h] : displays)
        for (float scale : scales)
            for (size_t sections : {size_t{8}, size_t{9}})
                for (size_t warnings : {size_t{0}, size_t{1}, size_t{5}})
                {
                    const FrameLayout layout = frameLayout(w, h, scale, sections, warnings);
                    expect(layout.sectionCount == sections, "the rail holds the sections asked for", w, h, scale, sections);
                    expect(layout.scale == frameScale(w, h, scale), "the frame scale depends on the display and the desktop alone", w, h, scale, sections);
                    std::vector<LayoutRect> parts = {layout.header, layout.status, layout.warnings, layout.card};
                    parts.insert(parts.end(), layout.sections.begin(), layout.sections.begin() + static_cast<std::ptrdiff_t>(sections));

                    bool allInside = inside(layout.panel, layout.display);
                    for (const LayoutRect& part : parts)
                        allInside = allInside && inside(part, layout.panel);
                    expect(allInside, "every part lies on the panel, and the panel on the display", w, h, scale, sections);

                    bool noOverlap = true;
                    for (size_t i = 0; i < parts.size(); i++)
                        for (size_t j = i + 1; j < parts.size(); j++)
                            noOverlap = noOverlap && apart(parts[i], parts[j]);
                    expect(noOverlap, "no part of the panel lies over another", w, h, scale, sections);

                    expect(layout.panel.x == 0.0f && layout.panel.y == 0.0f && layout.panel.h == h, "the panel is docked at the left edge, over the whole height", w, h, scale,
                           sections);
                    expect(layout.panel.w <= w * FrameDesign::shareOfDisplay + 0.01f, "the game keeps more than a third of the width to itself", w, h, scale, sections);
                    expect(std::fabs(layout.card.bottom() - h) < 0.01f && layout.card.h >= 400.0f * layout.scale, "the page reaches the bottom edge and has room to show", w,
                           h, scale, sections);
                    expect(std::fabs(layout.sections[sections - 1].bottom() - h) < 0.01f, "Settings sits at the foot of the rail", w, h, scale, sections);
                    if (w >= 800.0f && h >= 600.0f && scale == 1.0f)
                        expect(layout.scale >= 0.9f, "any display of at least 800 by 600 shows the overlay at 90% or more", w, h, scale, sections);
                }

    expect(std::fabs(frameLayout(1920, 1080, 1.0f, 8, 0).panel.w - 448.0f) < 0.01f, "a display with room shows the panel at its design width", 1920, 1080, 1.0f);
    const FrameLayout one  = frameLayout(3840, 2160, 1.0f, 8, 0);
    const FrameLayout more = frameLayout(3840, 2160, 1.5f, 8, 0);
    expect(std::fabs(more.panel.w / one.panel.w - 1.5f) < 0.001f && std::fabs(more.header.h / one.header.h - 1.5f) < 0.001f
               && std::fabs(more.sections[0].h / one.sections[0].h - 1.5f) < 0.001f,
           "on a display with room, the desktop scale scales the whole panel", 3840, 2160, 1.5f);
    expect(frameLayout(1280, 720, 2.0f, 8, 0).scale == frameLayout(1280, 720, 3.0f, 8, 0).scale, "a scale too big for the display is reduced to what fits", 1280, 720, 2.0f);

    for (const float scale : {1.0f, 1.25f, 1.5f, 2.0f})
    {
        const float gap = 8.0f * scale;
        bool        onGrid = true;
        for (float width = 30.0f * scale; width < 200.0f * scale; width += 0.37f)
        {
            const float snapped = widthOnGrid(width, gap);
            const float steps   = snapped / gap;
            onGrid              = onGrid && snapped >= width - 0.01f && snapped < width + gap && std::fabs(steps - std::round(steps)) < 0.001f;
        }
        if (!onGrid)
        {
            std::printf("FAIL: a choice tab is widened to the next whole number of gaps, never by a whole gap (scale %.2f)\n", scale);
            failures++;
        }
        const auto starts = [&](const std::vector<float>& widths) {
            std::vector<float> at;
            float              x = 0.0f;
            for (const float width : widths)
            {
                at.push_back(x);
                x += widthOnGrid(width * scale, gap) + gap;
            }
            return at;
        };
        bool apartOrAligned = true;
        for (const float a : starts({42.0f, 44.0f, 52.0f, 52.0f, 52.0f}))
            for (const float b : starts({96.0f, 34.0f, 36.0f}))
                apartOrAligned = apartOrAligned && (std::fabs(a - b) <= 0.75f || std::fabs(a - b) >= gap - 0.01f);
        if (!apartOrAligned)
        {
            std::printf("FAIL: the choices of two rows sharing a column start at the same place or a whole gap apart, never 2 px apart (scale %.2f)\n", scale);
            failures++;
        }
    }

    if (failures == 0)
        std::printf("frame layout: every case holds\n");
    return failures == 0 ? 0 : 1;
}
