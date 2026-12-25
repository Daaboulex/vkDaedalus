#include "../desktop_sheet.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

static int failures = 0;

static void expect(bool ok, const std::string& what)
{
    if (!ok)
    {
        std::printf("FAIL %s\n", what.c_str());
        failures++;
    }
}

static const std::string whole = "desktops=GNOME:ubuntu\nradius=9\nheight=34\npadding=9\nbuttonPadding=17\nspacing=6\noutline=no\nboldButtons=yes\naccentedRows=no\n";

static std::string problemOf(const std::string& text)
{
    std::string problem;
    return desktopSheetFrom(text, problem) ? "none" : problem;
}

static std::string without(const std::string& line)
{
    std::string text = whole;
    return text.erase(text.find(line), line.size() + 1);
}

static std::string with(const std::string& line, const std::string& instead)
{
    std::string text = whole;
    return text.replace(text.find(line), line.size(), instead);
}

int main(int argc, char** argv)
{
    std::string                       problem;
    const std::optional<DesktopSheet> gnome = desktopSheetFrom(whole, problem);
    expect(gnome && gnome->desktops == std::vector<std::string>{"GNOME", "ubuntu"} && gnome->style.empty()
               && gnome->shape == Shape{9, 34, 9, 17, 6, false, true, false},
           "a sheet's numbers and switches are read: " + problem);
    expect(gnome && serves(*gnome, "gnome") && serves(*gnome, "Ubuntu") && !serves(*gnome, "GNOME-Classic") && !serves(*gnome, ""),
           "a sheet serves the desktops it names, in any case, and no other");
    const std::optional<DesktopSheet> plasma = desktopSheetFrom("desktops=KDE\nstyle=org.kde.desktop\n", problem);
    expect(plasma && plasma->style == "org.kde.desktop", "a sheet can name the desktop's own style instead");

    expect(problemOf(without("radius=9")) == "radius is missing", "a missing number: " + problemOf(without("radius=9")));
    expect(problemOf(without("boldButtons=yes")) == "boldButtons is neither yes nor no", "a missing switch: " + problemOf(without("boldButtons=yes")));
    expect(problemOf(with("radius=9", "radius=25")) == "radius=25 is no whole number from 0 to 24", "a number out of range");
    expect(problemOf(with("radius=9", "radius=9px")) == "radius=9px is no whole number from 0 to 24", "a number with something behind it");
    expect(problemOf(with("outline=no", "outline=false")) == "outline is neither yes nor no", "a switch that is neither");
    expect(problemOf(whole + "radius=9\n") == "radius is set twice", "a key set twice");
    expect(problemOf(whole + "shadow=2\n") == "shadow is no key of a sheet", "a key no sheet has");
    expect(problemOf(whole + "a line\n") == "a line is not key=value", "a line that is no setting");
    expect(problemOf("desktops=KDE\nstyle=org.kde.desktop\nradius=4\n") == "radius has no place in a sheet that names a style", "a shape beside a style");
    expect(problemOf(without("desktops=GNOME:ubuntu")) == "desktops names no desktop" && problemOf(with("GNOME:ubuntu", "GNOME:")) == "desktops names no desktop",
           "a sheet for no desktop");

    for (int file = 1; file < argc; ++file)
    {
        std::ostringstream text;
        text << std::ifstream(argv[file]).rdbuf();
        expect(problemOf(text.str()) == "none", std::string(argv[file]) + ": " + problemOf(text.str()));
    }
    expect(argc > 1, "the sheets that ship are checked too");

    if (failures == 0)
        std::printf("desktop sheet: all cases passed\n");
    return failures == 0 ? 0 : 1;
}
