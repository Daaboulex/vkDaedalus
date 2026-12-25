#include "overlay/overlay_style.hpp"
#include "overlay/widgets.hpp"
#include "overlay/palette_names.hpp"
#include "config_serializer.hpp"
#include "imgui_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <unistd.h>

using namespace vkBasalt;

static int failures = 0;

static void expect(bool condition, const char* what)
{
    if (condition)
        return;
    std::printf("FAIL: %s\n", what);
    failures++;
}

static bool opaque(ImGuiCol colour)
{
    return ((ImGui::GetColorU32(colour) >> IM_COL32_A_SHIFT) & 0xFF) == 0xFF;
}

static std::string kdeglobals(const char* window, const char* view, const char* button, const char* text, const char* muted, const char* accent)
{
    const std::string inks = "ForegroundNormal=" + std::string(text) + "\nForegroundInactive=" + muted
                             + "\nForegroundNeutral=246,116,0\nForegroundPositive=39,174,96\nForegroundNegative=218,68,83\nForegroundActive=61,174,233\n";
    return "[General]\nColorScheme=Made up\n[Colors:Button]\nBackgroundNormal=" + std::string(button) + "\n" + inks + "[Colors:View]\nBackgroundNormal=" + view
           + "\nDecorationFocus=" + accent + "\n" + inks + "[Colors:Window]\nBackgroundNormal=" + window + "\n" + inks + "[Colors:Window][Inactive]\nBackgroundNormal=1,2,3\n";
}

static std::optional<DesktopColours> desktopFrom(const std::string& text)
{
    std::istringstream file(text);
    return desktopColoursFrom(file);
}

int main()
{
    ImGuiContext* context = ImGui::CreateContext();
    const auto luminance = [](const ImVec4& c) {
        const auto channel = [](float v) { return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); };
        return 0.2126f * channel(c.x) + 0.7152f * channel(c.y) + 0.0722f * channel(c.z);
    };
    const auto contrast = [&](const ImVec4& a, const ImVec4& b) {
        const float la = luminance(a), lb = luminance(b);
        return (std::max(la, lb) + 0.05f) / (std::min(la, lb) + 0.05f);
    };
    const auto same = [](const ImVec4& a, const ImVec4& b) { return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w; };
    const auto reads = [&](const OverlayPalette& p, const std::string& named) {
        const auto say = [&](bool condition, const char* what) { expect(condition, (named + ": " + what).c_str()); };
        const ImVec4 overWhite = ui::mix(p.panel, hexColour(0xFFFFFF), 1.0f - static_cast<float>(OVERLAY_OPACITY_PERCENT_RANGE.lowest) / 100.0f);
        for (const ImVec4& background : {p.panel, p.raised, p.row, p.control, overWhite})
        {
            for (const ImVec4& ink : {p.text, p.secondary, p.muted, p.faint})
                say(contrast(ink, background) >= 4.5f, "text of every weight reads at 4.5:1 on every surface, over a white picture too");
            for (const ImVec4& ink : {p.warn, p.ok, p.bad, p.info})
                say(contrast(ink, background) >= 4.5f, "warnings, success, errors and notes read at 4.5:1 on every surface, over a white picture too");
            say(contrast(p.accent, background) >= 3.0f, "the accent stands at 3:1 on every surface");
            for (Tone tone : {Tone::Ok, Tone::Muted, Tone::Warn, Tone::Bad, Tone::Info})
            {
                const ImVec4 fill = ui::mix(background, ui::toneInk(tone, p), ui::badgeTint);
                say(contrast(ui::badgeTextInk(tone, p), fill) >= 4.5f, "a badge's text reads at 4.5:1 on its own tinted fill on every surface");
                say(contrast(ui::toneInk(tone, p), fill) >= 3.0f, "a badge's icon stands at 3:1 on its own tinted fill on every surface");
            }
        }
        say(contrast(p.onStrong, p.strong) >= 4.5f, "button text reads at 4.5:1");
        say(contrast(p.text, p.tint) >= 4.5f, "text reads at 4.5:1 on what is chosen");
    };
    for (const PaletteName& name : paletteNames)
    {
        reads(overlayPalette(name.word), std::string(name.shown));
        for (const char* accent : {"000000", "ffffff", "ff0000", "00ff00", "0000ff", "ffff00", "808080", "3daee9", "1a1a2e"})
            reads(overlayPalette(name.word, accent), std::string(name.shown) + " with the accent " + accent);
    }

    const std::string breezeDark  = kdeglobals("32,35,38", "20,22,24", "41,44,48", "252,252,252", "161,169,177", "61,174,233");
    const std::string breezeLight = kdeglobals("239,240,241", "255,255,255", "252,252,252", "35,38,41", "112,125,138", "61,174,233");
    const std::string nearlyBlack = kdeglobals("0,0,0", "0,0,0", "16,16,16", "#cccccc", "80,80,80,255", "40,40,40");
    const auto        dark        = desktopFrom(breezeDark);
    expect(dark && same(dark->window, hexColour(0x202326)) && same(dark->view, hexColour(0x141618)) && same(dark->button, hexColour(0x292C30))
               && same(dark->text, hexColour(0xFCFCFC)) && same(dark->accent, hexColour(0x3DAEE9)),
           "KDE's colours are read from the groups that hold them, and a window's inactive colours are not taken for its own");
    for (const auto& [named, scheme] : {std::pair{"a dark KDE desktop", breezeDark}, {"a light KDE desktop", breezeLight}, {"a nearly black KDE desktop", nearlyBlack}})
    {
        const auto colours = desktopFrom(scheme);
        expect(colours.has_value(), "a complete KDE colour file is read");
        if (colours)
            reads(overlayPalette(followDesktop, {}, colours), named);
    }
    for (int level = 0; level <= 255; level++)
    {
        const std::string grey = std::to_string(level) + "," + std::to_string(level) + "," + std::to_string(level);
        reads(overlayPalette(followDesktop, {}, desktopFrom(kdeglobals(grey.c_str(), grey.c_str(), grey.c_str(), grey.c_str(), grey.c_str(), grey.c_str()))),
              "a KDE desktop with every colour " + grey);
    }
    expect(same(overlayPalette(followDesktop, {}, dark).panel, hexColour(0x202326)), "a dark KDE desktop gives the panel its window colour");
    const auto stepsFrom = [&](const ImVec4& from, const ImVec4& shown) {
        for (int step = 0; step <= 25; step++)
        {
            const ImVec4 onTheWay = ui::mix(from, hexColour(0xFFFFFF), static_cast<float>(step) / 25.0f);
            if (std::fabs(onTheWay.x - shown.x) + std::fabs(onTheWay.y - shown.y) + std::fabs(onTheWay.z - shown.z) < 0.002f)
                return step;
        }
        return -1;
    };
    expect(stepsFrom(dark->bad, overlayPalette(followDesktop, {}, dark).bad) > 1, "a KDE error colour that does not read is lightened in even steps, no further than it takes");
    const auto nordLike = desktopFrom(kdeglobals("46,52,64", "46,52,64", "59,66,82", "236,239,244", "216,222,233", "136,192,208"));
    expect(same(overlayPalette(followDesktop, {}, nordLike).panel, hexColour(0x2E3440)), "a KDE scheme of blue greys is dark enough to give the panel its window colour");
    expect(same(overlayPalette(followDesktop, {}, desktopFrom(breezeLight)).panel, overlayPalette("breeze").panel), "a light KDE desktop leaves the panel dark, as a page over a game");
    expect(!same(overlayPalette(followDesktop, {}, desktopFrom(breezeLight)).accent, overlayPalette("breeze").accent), "a light KDE desktop still gives its accent");
    DesktopColours lightAndClear = *dark;
    lightAndClear.window = lightAndClear.view = lightAndClear.button = hexColour(0xFFFFFF);
    lightAndClear.text = lightAndClear.muted = lightAndClear.warn = lightAndClear.ok = lightAndClear.bad = lightAndClear.info = hexColour(0x000000);
    expect(same(overlayPalette(followDesktop, {}, lightAndClear).panel, overlayPalette("breeze").panel), "a light KDE desktop leaves the panel dark even where its own text reads");
    expect(same(overlayPalette(followDesktop).accent, overlayPalette("breeze").accent), "without KDE's colours the overlay draws Breeze purple");
    expect(same(overlayPalette("breeze", {}, dark).panel, overlayPalette("breeze").panel), "only the scheme that follows the desktop takes its colours");
    const std::filesystem::path config = std::filesystem::temp_directory_path() / ("vkdaedalus-style-test." + std::to_string(getpid()));
    std::filesystem::create_directory(config);
    setenv("XDG_CONFIG_HOME", config.c_str(), 1);
    OverlayColours colours;
    expect(colours.follow(std::string(followDesktop), "") && same(activePalette().panel, overlayPalette("breeze").panel),
           "without a kdeglobals file the scheme that follows the desktop draws Breeze purple");
    colours.follow("breeze", "");
    std::ofstream(config / "kdeglobals") << breezeDark;
    expect(colours.follow(std::string(followDesktop), "") && same(activePalette().panel, hexColour(0x202326)),
           "the scheme that follows the desktop reads kdeglobals in the user's config folder when it is picked");
    expect(!colours.follow(std::string(followDesktop), ""), "colours that did not change ask for no new style");
    std::filesystem::remove_all(config);
    expect(colours.follow(std::string(followDesktop), "2ecc71") && same(activePalette().panel, hexColour(0x202326)), "another accent does not read the desktop's file again");
    colours.follow("breeze", "");
    expect(colours.follow(std::string(followDesktop), "") && same(activePalette().panel, overlayPalette("breeze").panel),
           "the scheme that follows the desktop reads its file again when it is picked again");

    for (const std::string& broken : {std::string(), breezeDark.substr(0, breezeDark.find("[Colors:Window]")), kdeglobals("32,35", "20,22,24", "41,44,48", "252,252,252", "161,169,177", "61,174,233"),
                                      kdeglobals("32,35,380", "20,22,24", "41,44,48", "252,252,252", "161,169,177", "61,174,233"),
                                      kdeglobals("32,35,38x", "20,22,24", "41,44,48", "252,252,252", "161,169,177", "61,174,233"),
                                      kdeglobals("black", "20,22,24", "41,44,48", "252,252,252", "161,169,177", "61,174,233")})
        expect(!desktopFrom(broken), "a KDE colour file with a colour missing or unreadable gives no colours");

    expect(accentFrom("9b59b6") == 0x9B59B6u && accentFrom("9B59B6") == 0x9B59B6u, "an accent is six hexadecimal digits");
    for (const char* wrong : {"", "#9b59b", "#9b59b6", "9b59b", "9b59b6ff", "9b59bg", " 9b59b", "-9b59b", "0x9b59", "purple"})
        expect(!accentFrom(wrong), "anything else is no accent");
    expect(same(overlayPalette("steel", "purple").accent, overlayPalette("steel").accent), "a scheme keeps its own accent when the one written is no colour");

    expect(same(overlayPalette("no such scheme").accent, overlayPalette("breeze").accent) && paletteNames[0].word == VkBasaltSettings{}.palette,
           "an unknown scheme draws Breeze purple, which is the default");
    colours.follow("steel", "");
    expect(same(activePalette().accent, overlayPalette("steel").accent), "the chosen scheme is the one the views draw with");
    colours.follow("breeze", "");
    applyOverlayStyle(ImGui::GetStyle(), activePalette());
    expect(opaque(ImGuiCol_PopupBg), "menus and popups are drawn fully opaque, so nothing behind them shows through");
    expect(opaque(ImGuiCol_WindowBg), "the panel is opaque but for the opacity set for it");
    expect(opaque(ImGuiCol_Button) && opaque(ImGuiCol_FrameBg), "buttons and fields are opaque");
    expect(ImGui::GetStyle().Colors[ImGuiCol_ModalWindowDimBg].w == 0.0f && ImGui::GetStyle().Colors[ImGuiCol_NavWindowingDimBg].w == 0.0f, "no dialog dims the game behind it");

    ImGuiStyle stock;
    ImGui::StyleColorsDark(&stock);
    for (int slot = 0; slot < ImGuiCol_COUNT; slot++)
    {
        const ImVec4 mine = ImGui::GetStyle().Colors[slot];
        const ImVec4 dark = stock.Colors[slot];
        const bool   same = mine.x == dark.x && mine.y == dark.y && mine.z == dark.z && mine.w == dark.w;
        if (same && mine.w > 0.0f)
        {
            std::printf("FAIL: %s keeps ImGui's own dark colour, so it draws outside the palette\n", ImGui::GetStyleColorName(slot));
            failures++;
        }
    }

    const ImGuiStyle base = ImGui::GetStyle();
    for (float scale : {0.62f, 1.0f, 1.25f, 1.5f, 2.0f, 3.0f})
    {
        ImGuiStyle scaled;
        scaleOverlayStyle(scaled, base, scale);
        const float frameHeight = FontSize::body * scale + scaled.FramePadding.y * 2.0f;
        if (std::fabs(frameHeight - ui::Size::control * scale) > 0.01f)
        {
            std::printf("FAIL: at scale %.2f ImGui's own frame height is %.2f, not the kit's %.2f, so a card sized on one overflows the other\n", scale, frameHeight,
                        ui::Size::control * scale);
            failures++;
        }
    }

    const OverlayFonts fonts = loadOverlayFonts(*ImGui::GetIO().Fonts);
    for (ImFont* font : {fonts.body, fonts.bold, fonts.heading})
    {
        expect(font != nullptr, "each built-in font loads");
        if (font == nullptr)
            continue;
        ImFontBaked* baked = font->GetFontBaked(FontSize::body);
        expect(baked != nullptr && baked->FindGlyphNoFallback('W') != nullptr && baked->FindGlyphNoFallback('7') != nullptr,
               "each built-in font has the letters and digits the overlay draws");
    }
    expect(fonts.body != fonts.bold && fonts.bold != fonts.heading, "the body, bold and heading faces are three fonts");

    ImGuiIO& io    = ImGui::GetIO();
    io.DisplaySize = ImVec2(800, 600);
    io.IniFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    const auto footerUnder = [](float contentHeight) {
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImVec2(400, 300));
        ImGui::Begin("card", nullptr, ImGuiWindowFlags_NoDecoration);
        ImGui::Dummy(ImVec2(10.0f, contentHeight));
        const float contentBottom = ImGui::GetItemRectMax().y;
        ui::footer();
        const float footerTop = ImGui::GetItemRectMin().y;
        ImGui::End();
        ImGui::EndFrame();
        return std::pair(contentBottom, footerTop);
    };
    const auto [shortBottom, shortFooter] = footerUnder(20.0f);
    expect(shortFooter > shortBottom + 150.0f, "under short content the footer stays pinned to the card's bottom");
    const auto [tallBottom, tallFooter] = footerUnder(500.0f);
    expect(tallFooter >= tallBottom, "under content taller than the card the footer goes below it, never over it");
    struct FooterLine
    {
        float noteRight;
        float buttonLeft;
        float buttonRight;
        float edge;
    };
    const auto footerLine = [&](const std::string& text) {
        ImGui::NewFrame();
        ui::beginFrame(fonts);
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImVec2(400, 300));
        ImGui::Begin("footer line", nullptr, ImGuiWindowFlags_NoDecoration);
        FooterLine line{};
        line.edge          = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        const float button = ui::buttonWidth("Apply");
        ui::footer();
        ui::footerNote(text, button);
        line.noteRight = ImGui::GetItemRectMax().x;
        ui::alignRight(button);
        ui::button("Apply");
        line.buttonLeft  = ImGui::GetItemRectMin().x;
        line.buttonRight = ImGui::GetItemRectMax().x;
        ImGui::End();
        ImGui::EndFrame();
        return line;
    };
    for (const std::string& text : {std::string("Saved"), std::string(300, 'w')})
    {
        const FooterLine line = footerLine(text);
        expect(std::fabs(line.buttonRight - line.edge) < 0.5f && line.noteRight <= line.buttonLeft - ui::Size::gap + 0.5f,
               "a footer's text, however long, leaves its button whole at the right edge");
    }
    const auto namedRow = [&](const std::string& words) {
        ImGui::NewFrame();
        ui::beginFrame(fonts);
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImVec2(400, 300));
        ImGui::Begin("named row", nullptr, ImGuiWindowFlags_NoDecoration);
        FooterLine line{};
        line.edge          = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        const float button = ui::buttonWidth("x");
        ui::twoLineName(words, words, "", button);
        line.noteRight = ImGui::GetItemRectMax().x;
        ui::alignRight(button);
        ui::button("x");
        line.buttonLeft  = ImGui::GetItemRectMin().x;
        line.buttonRight = ImGui::GetItemRectMax().x;
        ImGui::End();
        ImGui::EndFrame();
        return line;
    };
    for (const std::string& words : {std::string("Speed"), std::string(300, 'w')})
    {
        const FooterLine line = namedRow(words);
        expect(std::fabs(line.buttonRight - line.edge) < 0.5f && line.noteRight <= line.buttonLeft - ui::Size::gap + 0.5f,
               "a name over its caption, however long, leaves the button behind it whole at the right edge");
    }
    const auto tipOver = [&](ImVec2 mouse) {
        std::string shown;
        for (int frame = 0; frame < 60; frame++)
        {
            io.AddMousePosEvent(mouse.x, mouse.y);
            ImGui::NewFrame();
            ui::beginFrame(fonts);
            ImGui::SetNextWindowPos(ImVec2(0, 0));
            ImGui::SetNextWindowSize(ImVec2(400, 300));
            ImGui::Begin("definition", nullptr, ImGuiWindowFlags_NoDecoration);
            ui::twoLineName("Speed", "A_LONG_DEFINITION", ", used by one effect", ui::buttonWidth("x"));
            ui::resetMark("Speed", true, "7");
            ImGui::End();
            shown.clear();
            for (const ImGuiWindow* window : GImGui->Windows)
                if ((window->Flags & ImGuiWindowFlags_Tooltip) != 0 && window->Active && !window->Hidden)
                    for (const char* words : {"A_LONG_DEFINITION, used by one effect", "Set back to the default, 7"})
                        if (std::fabs(window->ContentSize.x - ImGui::CalcTextSize(words).x) < 1.5f)
                            shown = words;
            ImGui::EndFrame();
        }
        return shown;
    };
    const float nameLeft  = ImGui::GetStyle().WindowPadding.x;
    const float nameTop   = ImGui::GetStyle().WindowPadding.y;
    const float nameRight = nameLeft + ImGui::CalcTextSize("Speed").x;
    expect(tipOver(ImVec2(nameLeft + 4.0f, nameTop + 6.0f)) == "A_LONG_DEFINITION, used by one effect", "a definition's name tells in full what the row had to shorten");
    expect(tipOver(ImVec2(nameRight + ui::Size::gap + 4.0f, nameTop + 6.0f)) == "Set back to the default, 7", "the arrow behind a name tells its default, though the caption below is longer");
    io.AddMousePosEvent(-1.0f, -1.0f);
    struct ListAndFooter
    {
        float listBottom;
        float belowBottom;
        float footerTop;
        float inside;
        float outside;
        float listRight;
        float windowRight;
    };
    const auto listAbove = [&](float kept) {
        ListAndFooter seen{};
        for (int frame = 0; frame < 2; frame++)
        {
            ImGui::NewFrame();
            ui::beginFrame(fonts);
            ImGui::SetNextWindowPos(ImVec2(0, 0));
            ImGui::SetNextWindowSize(ImVec2(400, 300));
            ImGui::Begin("list card", nullptr, ImGuiWindowFlags_NoDecoration);
            seen.outside     = ImGui::GetContentRegionAvail().x;
            seen.windowRight = ImGui::GetWindowPos().x + ImGui::GetWindowSize().x;
            ui::beginScrollArea("list", kept);
            seen.inside = ImGui::GetContentRegionAvail().x;
            ImGui::Dummy(ImVec2(10.0f, 900.0f));
            ui::endScrollArea();
            seen.listBottom = ImGui::GetItemRectMax().y;
            seen.listRight  = ImGui::GetItemRectMax().x;
            if (kept > 0.0f)
            {
                ImGui::Dummy(ImVec2(10.0f, kept - ImGui::GetStyle().ItemSpacing.y));
                seen.belowBottom = ImGui::GetItemRectMax().y;
            }
            ui::footer();
            seen.footerTop = ImGui::GetItemRectMin().y;
            ImGui::End();
            ImGui::EndFrame();
        }
        return seen;
    };
    const ListAndFooter filled = listAbove(0.0f);
    expect(filled.footerTop == shortFooter && filled.listBottom <= filled.footerTop, "a list longer than the page scrolls and leaves the footer where it is pinned");
    expect(filled.inside == filled.outside && filled.listRight == filled.windowRight, "a list's rows are as wide as the page's, and its scroll bar sits in the padding beside them");
    const ListAndFooter shared = listAbove(80.0f);
    expect(shared.footerTop == shortFooter && shared.belowBottom <= shared.footerTop && shared.listBottom < filled.listBottom - 79.0f,
           "a list that keeps room below it leaves that room and the footer's place");

    ImGui::NewFrame();
    ui::beginFrame(fonts);
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(400, 300));
    ImGui::Begin("panels", nullptr, ImGuiWindowFlags_NoDecoration);
    const float widthBefore = ImGui::GetContentRegionAvail().x;
    const float leftBefore  = ImGui::GetCursorScreenPos().x;
    ui::beginPanel();
    ui::factRow("first", "1 ms");
    const ImVec2 firstMin = ImGui::GetItemRectMin();
    const ImVec2 firstMax = ImGui::GetItemRectMax();
    ui::factRow("second", "2 ms", ui::Mark::Estimated);
    const ImVec2 secondMin = ImGui::GetItemRectMin();
    const ImVec2 secondMax = ImGui::GetItemRectMax();
    const float  insideWidth = ImGui::GetContentRegionAvail().x;
    ui::panelRow(ui::Size::control);
    const float between = ui::px(ui::Size::groupGap);
    const float half    = (ImGui::GetContentRegionAvail().x - between) * 0.5f;
    ui::factCell("left", "5 ms", ui::Mark::Measured, nullptr, half);
    const ImVec2 leftMin = ImGui::GetItemRectMin();
    ImGui::SameLine(0.0f, between);
    ui::factCell("right", "6 ms", ui::Mark::Measured, nullptr, half);
    const ImVec2 rightMin = ImGui::GetItemRectMin();
    const ImVec2 rightMax = ImGui::GetItemRectMax();
    ui::endPanel();
    expect(secondMin.y == firstMax.y, "a panel's rows sit one under another with no gap");
    expect(leftMin.y == secondMax.y && rightMin.y == leftMin.y, "two cells in one panel row share that row, under the row before");
    expect(rightMin.x > leftMin.x + half && rightMax.x > secondMax.x - 0.5f && rightMax.x < secondMax.x + 0.5f, "a row of two cells ends where a full row ends");
    expect(firstMin.x == leftBefore && insideWidth == widthBefore, "a panel's rows start and end where the page's own text does");
    expect(ImGui::GetContentRegionAvail().x == widthBefore, "the content width comes back after a panel");
    if (ImGui::BeginTable("two", 2))
    {
        ImGui::TableNextColumn();
        ui::beginPanel();
        ui::factRow("in a table", "3 ms");
        ui::endPanel();
        ImGui::TableNextColumn();
        ui::beginPanel();
        ui::beginPanel();
        ui::factRow("nested", "4 ms");
        ui::endPanel();
        ui::endPanel();
        ImGui::EndTable();
    }
    ImGui::End();
    ImGui::Render();
    expect(ImGui::GetDrawData() != nullptr && ImGui::GetDrawData()->CmdLists.Size > 0, "panels inside a table and inside each other still draw");

    struct RowEnd
    {
        ImGuiID last;
        ImGuiID badge;
        ImGuiID control;
        float   right;
        float   edge;
    };
    const auto rowEnd = [&](bool pending, bool atRight) {
        ImGui::NewFrame();
        ui::beginFrame(fonts);
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImVec2(400, 300));
        ImGui::Begin("next launch", nullptr, ImGuiWindowFlags_NoDecoration);
        RowEnd row{};
        row.edge  = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        row.badge = ImGui::GetID("Row next launch");
        ui::label("Row");
        if (atRight)
            ui::nextLaunchAtRight("Row", pending);
        else
        {
            ui::alignRight(ui::buttonWidth("Set", ui::Kind::Secondary, true) + ui::nextLaunchRoom(pending));
            ui::lineButton("Set");
            row.control = ImGui::GetItemID();
            ui::nextLaunch("Row", pending);
        }
        row.last  = ImGui::GetItemID();
        row.right = ImGui::GetItemRectMax().x;
        ImGui::End();
        ImGui::EndFrame();
        return row;
    };
    const RowEnd inlineWaiting = rowEnd(true, false);
    expect(inlineWaiting.last == inlineWaiting.badge && std::fabs(inlineWaiting.right - inlineWaiting.edge) < 0.5f,
           "a Next launch badge after a right-aligned control fills the room kept for it and ends at the row's right edge");
    const RowEnd inlineSettled = rowEnd(false, false);
    expect(inlineSettled.last == inlineSettled.control && std::fabs(inlineSettled.right - inlineSettled.edge) < 0.5f,
           "with nothing waiting no badge is drawn and the control keeps the row's right edge");
    const RowEnd rightWaiting = rowEnd(true, true);
    expect(rightWaiting.last == rightWaiting.badge && std::fabs(rightWaiting.right - rightWaiting.edge) < 0.5f,
           "a Next launch badge at the right ends at the row's right edge");
    const RowEnd rightSettled = rowEnd(false, true);
    expect(rightSettled.last != rightSettled.badge, "a row whose saved value is what runs draws no Next launch badge");

    struct Rows
    {
        float right;
        float edge;
        float noteTop;
        float noteBottom;
        float sliderBottom;
        float nextTop;
        float badgeRight;
        float switchLeft;
        bool  value;
    };
    const auto drawRows = [&](ImVec2 mouse, bool down, bool value) {
        Rows seen{};
        io.AddMousePosEvent(mouse.x, mouse.y);
        io.AddMouseButtonEvent(0, down);
        ImGui::NewFrame();
        ui::beginFrame(fonts);
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImVec2(400, 300));
        ImGui::Begin("rows", nullptr, ImGuiWindowFlags_NoDecoration);
        seen.edge = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        ui::beginPanel();
        ui::panelRow();
        ui::toggle("Row", &value);
        seen.value      = value;
        seen.right      = ImGui::GetItemRectMax().x;
        seen.switchLeft = ui::switchLeft();
        ui::nextLaunchAtRight("Row", true);
        seen.badgeRight = ImGui::GetItemRectMax().x;
        float level     = 0.5f;
        ui::sliderRowBegin("Level", "0.50");
        ui::sliderFloat("##Level", &level, 0.0f, 1.0f);
        seen.sliderBottom = ImGui::GetItemRectMax().y;
        ui::sliderRowEnd("0.50");
        ui::rowNote("A note on the level, long enough to need a second line in a window as narrow as this one is.", activePalette().muted);
        seen.noteTop    = ImGui::GetItemRectMin().y;
        seen.noteBottom = ImGui::GetItemRectMax().y;
        ui::panelRow();
        seen.nextTop = ImGui::GetCursorScreenPos().y;
        ui::label("Next");
        ui::endPanel();
        ImGui::End();
        ImGui::EndFrame();
        return seen;
    };
    drawRows(ImVec2(-1, -1), false, false);
    const Rows rest = drawRows(ImVec2(-1, -1), false, false);
    expect(std::fabs(rest.right - rest.edge) < 0.5f, "a toggle ends at the row's right edge");
    expect(rest.badgeRight <= rest.switchLeft - 1.0f, "a toggle's Next launch badge stands left of its switch");
    expect(rest.noteTop >= rest.sliderBottom, "a note under a slider starts below the slider");
    expect(rest.nextTop >= rest.noteBottom + ui::Size::gap, "the row after a note starts a gap below the note");
    const ImVec2 onTheName(30.0f, 30.0f);
    drawRows(onTheName, false, false);
    drawRows(onTheName, true, false);
    expect(drawRows(onTheName, false, false).value, "a click on a toggle's name switches it");
    drawRows(ImVec2(-1, -1), false, false);

    const auto statusLine = [&](float keptAtRight) {
        const std::vector<ui::StatusBadge> badges = {{Badge{Tone::Ok, std::nullopt, "On"}, ""}, {Badge{Tone::Warn, std::nullopt, "2 changes at next launch"}, ""}};
        ImGui::NewFrame();
        ui::beginFrame(fonts);
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImVec2(400, 300));
        ImGui::Begin("status", nullptr, ImGuiWindowFlags_NoDecoration);
        const float edge = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        ui::heading("Heading");
        const size_t beside = ui::badgesBeside(badges, keptAtRight);
        const bool   fits   = ImGui::GetItemRectMax().x <= edge - keptAtRight;
        ui::badgesBelow(badges, beside);
        ImGui::End();
        ImGui::EndFrame();
        return std::pair(beside, fits);
    };
    expect(statusLine(40.0f) == std::pair(size_t{2}, true), "badges that fit stand beside the heading");
    expect(statusLine(200.0f) == std::pair(size_t{1}, true), "a badge that would run into what the line keeps at its right goes below the heading");
    ImGui::DestroyContext(context);
    if (failures)
        std::printf("%d overlay style check(s) failed\n", failures);
    return failures ? 1 : 0;
}
