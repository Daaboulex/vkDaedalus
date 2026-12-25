#ifndef APP_DESKTOP_SHEET_HPP_INCLUDED
#define APP_DESKTOP_SHEET_HPP_INCLUDED

#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct Shape
{
    int  radius        = 4;
    int  height        = 32;
    int  padding       = 8;
    int  buttonPadding = 12;
    int  spacing       = 6;
    bool outline       = true;
    bool boldButtons   = false;
    bool accentedRows  = true;

    bool operator==(const Shape&) const = default;
};

struct DesktopSheet
{
    std::vector<std::string> desktops;
    std::string              style;
    Shape                    shape;

    bool operator==(const DesktopSheet&) const = default;
};

std::optional<DesktopSheet> desktopSheetFrom(std::string_view text, std::string& problem);

bool serves(const DesktopSheet& sheet, std::string_view desktop);

#endif
