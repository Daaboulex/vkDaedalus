#include "overlay/palette.hpp"
#include "config_serializer.hpp"
#include "overlay/palette_names.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace vkBasalt
{
    namespace ui
    {
        ImVec4 mix(const ImVec4& a, const ImVec4& b, float t)
        {
            return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
        }

        ImVec4 toneInk(Tone tone, const OverlayPalette& p)
        {
            switch (tone)
            {
                case Tone::Ok: return p.ok;
                case Tone::Warn: return p.warn;
                case Tone::Bad: return p.bad;
                case Tone::Info: return p.info;
                case Tone::Muted: break;
            }
            return p.muted;
        }

        ImVec4 badgeTextInk(Tone tone, const OverlayPalette& p)
        {
            return mix(toneInk(tone, p), p.bright, 0.25f);
        }
    }

    namespace
    {
        struct Surfaces
        {
            uint32_t panel, raised, row, control, bar;
        };

        constexpr Surfaces plain{0x101317, 0x1A222C, 0x151A21, 0x1B2129, 0x0B0D10};
        constexpr Surfaces breezeDark{0x1B1E20, 0x292C30, 0x202326, 0x31363B, 0x141618};
        constexpr uint32_t breezePurple = 0x9B59B6;

        float luminance(const ImVec4& c)
        {
            const auto channel = [](float v) { return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); };
            return 0.2126f * channel(c.x) + 0.7152f * channel(c.y) + 0.0722f * channel(c.z);
        }

        float contrast(const ImVec4& a, const ImVec4& b)
        {
            const auto [dark, light] = std::minmax({luminance(a), luminance(b)});
            return (light + 0.05f) / (dark + 0.05f);
        }

        std::array<ImVec4, 5> surfacesOf(const OverlayPalette& p)
        {
            constexpr float leastOpaque = static_cast<float>(OVERLAY_OPACITY_PERCENT_RANGE.lowest) / 100.0f;
            return {p.panel, p.raised, p.row, p.control, ui::mix(p.panel, hexColour(0xFFFFFF), 1.0f - leastOpaque)};
        }

        bool readsOnEverySurface(const ImVec4& ink, const OverlayPalette& p, float ratio)
        {
            return std::ranges::all_of(surfacesOf(p), [&](const ImVec4& surface) { return contrast(ink, surface) >= ratio; });
        }

        template<typename Passes>
        ImVec4 firstOnTheWay(const ImVec4 from, const ImVec4& to, Passes&& passes)
        {
            constexpr int steps = 25;
            for (int i = 0; i < steps; i++)
                if (const ImVec4 colour = ui::mix(from, to, static_cast<float>(i) / steps); passes(colour))
                    return colour;
            return to;
        }

        ImVec4 readable(const ImVec4& ink, const OverlayPalette& p, float ratio)
        {
            return firstOnTheWay(ink, hexColour(0xFFFFFF), [&](const ImVec4& colour) { return readsOnEverySurface(colour, p, ratio); });
        }

        bool toneReads(const OverlayPalette& p, Tone tone)
        {
            const ImVec4 ink = ui::toneInk(tone, p);
            return readsOnEverySurface(ink, p, 4.7f)
                && std::ranges::all_of(surfacesOf(p), [&](const ImVec4& surface) { return contrast(ui::badgeTextInk(tone, p), ui::mix(surface, ink, ui::badgeTint)) >= 4.6f; });
        }

        struct ToneInk
        {
            ImVec4 OverlayPalette::*ink;
            Tone tone;
        };

        constexpr std::array<ToneInk, 5> toneInks = {{
            {&OverlayPalette::muted, Tone::Muted},
            {&OverlayPalette::warn, Tone::Warn},
            {&OverlayPalette::ok, Tone::Ok},
            {&OverlayPalette::bad, Tone::Bad},
            {&OverlayPalette::info, Tone::Info},
        }};

        OverlayPalette withReadableInks(OverlayPalette p)
        {
            for (const ToneInk& each : toneInks)
                p.*each.ink = firstOnTheWay(p.*each.ink, hexColour(0xFFFFFF), [&](const ImVec4& colour) {
                    p.*each.ink = colour;
                    return toneReads(p, each.tone);
                });
            p.faint = readable(p.faint, p, 4.7f);
            return p;
        }

        bool everyInkReads(const OverlayPalette& p)
        {
            return readsOnEverySurface(p.text, p, 4.7f) && std::ranges::all_of(toneInks, [&](const ToneInk& each) { return toneReads(p, each.tone); });
        }

        OverlayPalette accented(OverlayPalette p, const ImVec4& accent)
        {
            const ImVec4 white = hexColour(0xFFFFFF);
            p.onStrong         = white;
            p.strong           = firstOnTheWay(accent, hexColour(0x000000), [&](const ImVec4& colour) { return contrast(white, colour) >= 4.6f; });
            p.strong           = firstOnTheWay(p.strong, white, [&](const ImVec4& colour) { return contrast(colour, p.control) >= 1.2f; });
            p.accent           = readable(accent, p, 3.6f);
            p.tint             = ui::mix(p.panel, p.accent, 0.22f);
            return p;
        }

        OverlayPalette paletteOf(uint32_t accent, uint32_t strong, uint32_t tint, Surfaces surfaces, uint32_t warn, uint32_t ok, uint32_t bad, uint32_t info)
        {
            OverlayPalette p;
            p.accent   = hexColour(accent);
            p.strong   = hexColour(strong);
            p.onStrong = hexColour(0xFFFFFF);
            p.panel    = hexColour(surfaces.panel);
            p.raised   = hexColour(surfaces.raised);
            p.row      = hexColour(surfaces.row);
            p.control  = hexColour(surfaces.control);
            p.bar      = hexColour(surfaces.bar);
            p.tint     = hexColour(tint);
            p.warn     = hexColour(warn);
            p.ok       = hexColour(ok);
            p.bad      = hexColour(bad);
            p.info     = hexColour(info);
            return withReadableInks(p);
        }

        OverlayPalette neutral(uint32_t accent, uint32_t strong, uint32_t tint)
        {
            return paletteOf(accent, strong, tint, plain, 0xF2A541, 0x7EE0A1, 0xF06A6A, accent);
        }

        OverlayPalette breeze()
        {
            OverlayPalette p = paletteOf(breezePurple, breezePurple, breezePurple, breezeDark, 0xFF8E2B, 0x3DC47A, 0xF5838D, 0x3DAEE9);
            p.text           = hexColour(0xFCFCFC);
            p.secondary      = hexColour(0xD5D9DD);
            p.muted          = hexColour(0xA9B1B8);
            p.faint          = hexColour(0x9AA2A9);
            p.disabled       = hexColour(0x6F777E);
            p.line           = hexColour(0x2E3236);
            p.edge           = hexColour(0x4B5157);
            p.chipEdge       = hexColour(0x4B5157);
            p.well           = hexColour(0x141618);
            p.hairline       = hexColour(0xFFFFFF, 0.08f);
            return accented(withReadableInks(p), hexColour(breezePurple));
        }

        OverlayPalette ofDesktop(const DesktopColours& desktop)
        {
            const ImVec4   white = hexColour(0xFFFFFF);
            const ImVec4   black = hexColour(0x000000);
            OverlayPalette p     = breeze();
            p.panel     = desktop.window;
            p.raised    = desktop.button;
            p.row       = ui::mix(desktop.window, white, 0.02f);
            p.control   = ui::mix(desktop.button, white, 0.04f);
            p.bar       = ui::mix(desktop.window, black, 0.3f);
            p.well      = ui::mix(desktop.view, black, 0.1f);
            p.text      = readable(desktop.text, p, 6.0f);
            p.bright    = white;
            p.muted     = desktop.muted;
            p.warn      = desktop.warn;
            p.ok        = desktop.ok;
            p.bad       = desktop.bad;
            p.info      = desktop.info;
            p.faint     = desktop.muted;
            p           = withReadableInks(p);
            if (luminance(desktop.text) < luminance(desktop.window) || !everyInkReads(p))
                return accented(breeze(), desktop.accent);
            p.secondary = ui::mix(p.text, p.muted, 0.4f);
            p.disabled  = ui::mix(p.panel, p.muted, 0.6f);
            p.line      = ui::mix(p.panel, p.text, 0.08f);
            p.edge      = ui::mix(p.control, p.text, 0.15f);
            p.chipEdge  = p.edge;
            return accented(p, desktop.accent);
        }

        const std::array<OverlayPalette, paletteNames.size()>& palettes()
        {
            static const std::array<OverlayPalette, paletteNames.size()> all = {
                breeze(),
                breeze(),
                paletteOf(0xA88FD0, 0x6E4E8C, 0x241F30, {0x121117, 0x1E1B26, 0x17151D, 0x201D29, 0x0B0A0E}, 0xDEAA7C, 0xC6E8AA, 0xD16563, 0xACCEDF),
                paletteOf(0xC455FC, 0x8B2FD0, 0x26173A, {0x121019, 0x211A2E, 0x18151F, 0x221C2D, 0x0B0A10}, 0xFC8C54, 0xA4FC4C, 0xF45C54, 0x9CDCFC),
                neutral(0xC455FC, 0x8B2FD0, 0x26173A),
                neutral(0x6EA8FE, 0x2F6FDE, 0x13223A),
                neutral(0x7C9CFF, 0x3D5BD9, 0x172040),
                neutral(0x9DB4D0, 0x47627F, 0x1A222C),
                neutral(0x67D4F5, 0x11779A, 0x0E2A33),
                neutral(0xE879F9, 0xA3329F, 0x2C1530),
                paletteOf(0x6EA8FE, 0x2F6FDE, 0x1C2A42, {0x1C2129, 0x283040, 0x232A33, 0x2A313C, 0x151920}, 0xF2A541, 0x7EE0A1, 0xF17070, 0x6EA8FE),
            };
            return all;
        }
    }

    OverlayPalette overlayPalette(std::string_view word, std::string_view accent, const std::optional<DesktopColours>& desktop)
    {
        OverlayPalette shown = palettes()[0];
        for (size_t i = 0; i < paletteNames.size(); i++)
            if (paletteNames[i].word == word)
                shown = palettes()[i];
        if (word == followDesktop && desktop)
            shown = ofDesktop(*desktop);
        const std::optional<uint32_t> chosen = accentFrom(accent);
        return chosen ? accented(shown, hexColour(*chosen)) : shown;
    }
}
