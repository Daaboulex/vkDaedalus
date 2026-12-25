#include "desktop_sheet.hpp"

#include <algorithm>
#include <charconv>
#include <map>

namespace
{
    using Lines = std::map<std::string, std::string, std::less<>>;

    std::vector<std::string> partsOf(std::string_view text, char between)
    {
        std::vector<std::string> parts;
        for (size_t at = 0; at <= text.size();)
        {
            const size_t end = std::min(text.find(between, at), text.size());
            parts.emplace_back(text.substr(at, end - at));
            at = end + 1;
        }
        return parts;
    }

    bool sameName(std::string_view a, std::string_view b)
    {
        const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
        return std::ranges::equal(a, b, {}, lower, lower);
    }

    bool takeNumber(Lines& lines, const char* key, int least, int most, int& number, std::string& problem)
    {
        const auto line = lines.extract(key);
        if (!line)
        {
            problem = std::string(key) + " is missing";
            return false;
        }
        const std::string& text      = line.mapped();
        const auto [end, error]      = std::from_chars(text.data(), text.data() + text.size(), number);
        const bool wholeTextIsNumber = error == std::errc() && end == text.data() + text.size();
        if (!wholeTextIsNumber || number < least || number > most)
            problem = std::string(key) + "=" + text + " is no whole number from " + std::to_string(least) + " to " + std::to_string(most);
        return problem.empty();
    }

    bool takeSwitch(Lines& lines, const char* key, bool& on, std::string& problem)
    {
        const auto line = lines.extract(key);
        if (!line || (line.mapped() != "yes" && line.mapped() != "no"))
        {
            problem = std::string(key) + " is neither yes nor no";
            return false;
        }
        on = line.mapped() == "yes";
        return true;
    }
}

std::optional<DesktopSheet> desktopSheetFrom(std::string_view text, std::string& problem)
{
    problem.clear();
    Lines lines;
    for (const std::string& line : partsOf(text, '\n'))
    {
        if (line.empty())
            continue;
        const size_t equals = line.find('=');
        if (equals == std::string::npos || !lines.emplace(line.substr(0, equals), line.substr(equals + 1)).second)
        {
            problem = equals == std::string::npos ? line + " is not key=value" : line.substr(0, equals) + " is set twice";
            return std::nullopt;
        }
    }

    DesktopSheet sheet;
    const auto   desktops = lines.extract("desktops");
    if (desktops)
        sheet.desktops = partsOf(desktops.mapped(), ':');
    if (sheet.desktops.empty() || std::ranges::any_of(sheet.desktops, &std::string::empty))
    {
        problem = "desktops names no desktop";
        return std::nullopt;
    }
    if (const auto style = lines.extract("style"))
        sheet.style = style.mapped();
    else if (!takeNumber(lines, "radius", 0, 24, sheet.shape.radius, problem) || !takeNumber(lines, "height", 24, 64, sheet.shape.height, problem)
             || !takeNumber(lines, "padding", 0, 24, sheet.shape.padding, problem)
             || !takeNumber(lines, "buttonPadding", 0, 32, sheet.shape.buttonPadding, problem)
             || !takeNumber(lines, "spacing", 0, 24, sheet.shape.spacing, problem) || !takeSwitch(lines, "outline", sheet.shape.outline, problem)
             || !takeSwitch(lines, "boldButtons", sheet.shape.boldButtons, problem) || !takeSwitch(lines, "accentedRows", sheet.shape.accentedRows, problem))
        return std::nullopt;
    if (!lines.empty())
    {
        problem = lines.begin()->first + (sheet.style.empty() ? " is no key of a sheet" : " has no place in a sheet that names a style");
        return std::nullopt;
    }
    return sheet;
}

bool serves(const DesktopSheet& sheet, std::string_view desktop)
{
    return std::ranges::any_of(sheet.desktops, [&](const std::string& name) { return sameName(name, desktop); });
}
