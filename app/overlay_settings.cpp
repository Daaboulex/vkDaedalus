#include "overlay_settings.hpp"

#include "choice.hpp"
#include "overlay/hud.hpp"
#include "overlay/palette_names.hpp"

#include <array>
#include <optional>
#include <string>
#include <utility>

using namespace vkBasalt;

namespace
{
    constexpr std::array<std::pair<const char*, const char*>, 20> offeredKeys = {{
        {"End", "End"}, {"Home", "Home"}, {"Insert", "Insert"}, {"Delete", "Delete"}, {"Prior", "Page Up"}, {"Next", "Page Down"}, {"Pause", "Pause"},
        {"Scroll_Lock", "Scroll Lock"}, {"F1", "F1"}, {"F2", "F2"}, {"F3", "F3"}, {"F4", "F4"}, {"F5", "F5"}, {"F6", "F6"}, {"F7", "F7"}, {"F8", "F8"},
        {"F9", "F9"}, {"F10", "F10"}, {"F11", "F11"}, {"F12", "F12"},
    }};

    QString text(std::string_view words)
    {
        return QString::fromUtf8(words.data(), static_cast<qsizetype>(words.size()));
    }

    QString shownKey(const std::string& key)
    {
        for (const auto& [word, shown] : offeredKeys)
            if (key == word)
                return QString::fromUtf8(shown);
        return QString::fromStdString(key);
    }
}

OverlaySettings::OverlaySettings(QObject* parent) : QObject(parent)
{
    settings.initialize();
}

QString OverlaySettings::key() const
{
    return QString::fromStdString(settings.getOverlayKey());
}

void OverlaySettings::setKey(const QString& key)
{
    settings.setOverlayKey(key.toStdString());
    save();
}

QString OverlaySettings::keyShown() const
{
    return shownKey(settings.getOverlayKey());
}

QVariantList OverlaySettings::keyChoices() const
{
    const std::vector<KeyUse> others = {
        {"effects", settings.getToggleKey()},
        {"apply", settings.getReloadKey()},
        {"preview", settings.getPreviewKey()},
        {"frame generation", settings.getFrameGenerationKey()},
    };
    QVariantList choices;
    bool         offered = false;
    for (const auto& [word, shown] : offeredKeys)
    {
        const bool inUse = settings.getOverlayKey() == word;
        offered          = offered || inUse;
        if (inUse || keyTakenBy(word, others).empty())
            choices.append(choice(QString::fromUtf8(shown), QString::fromUtf8(word)));
    }
    if (!offered)
        choices.prepend(choice(keyShown(), key()));
    return choices;
}

QString OverlaySettings::colours() const
{
    return QString::fromStdString(settings.getPalette());
}

void OverlaySettings::setColours(const QString& colours)
{
    settings.setPalette(colours.toStdString());
    save();
}

QVariantList OverlaySettings::colourChoices() const
{
    QVariantList choices;
    for (const PaletteName& name : paletteNames)
        choices.append(choice(text(name.shown), text(name.word)));
    return choices;
}

bool OverlaySettings::ownAccent() const
{
    return accentFrom(settings.getAccent()).has_value();
}

QColor OverlaySettings::accent() const
{
    const std::optional<uint32_t> own = accentFrom(settings.getAccent());
    return own ? QColor::fromRgb(*own) : QColor();
}

void OverlaySettings::setAccent(const QColor& accent)
{
    settings.setAccent(accent.name().mid(1).toStdString());
    save();
}

void OverlaySettings::useSchemeAccent()
{
    settings.setAccent("");
    save();
}

QString OverlaySettings::hud() const
{
    return settings.getHud() ? QString::fromStdString(settings.getHudItems()) : QString();
}

void OverlaySettings::setHud(const QString& hud)
{
    settings.setHud(!hud.isEmpty());
    if (!hud.isEmpty())
        settings.setHudItems(hud.toStdString());
    save();
}

QVariantList OverlaySettings::hudChoices() const
{
    QVariantList choices = {choice(QStringLiteral("Off"), QString())};
    bool         listed  = !settings.getHud();
    for (const HudPreset& preset : hudPresets())
    {
        const std::string items = hudItemsWord(preset.items);
        listed                  = listed || items == settings.getHudItems();
        choices.append(choice(text(preset.shown), QString::fromStdString(items)));
    }
    if (!listed)
        choices.append(choice(QStringLiteral("Custom"), hud()));
    return choices;
}

QString OverlaySettings::notice() const
{
    return QString::fromLatin1(launchNoticeWord(settings.getLaunchNotice()));
}

void OverlaySettings::setNotice(const QString& notice)
{
    if (const std::optional<LaunchNotice> chosen = launchNoticeFrom(notice.toStdString()))
        settings.setLaunchNotice(*chosen);
    save();
}

QVariantList OverlaySettings::noticeChoices() const
{
    QVariantList choices;
    for (const LaunchNoticeChoice& offered : launchNoticeChoices)
        choices.append(choice(QString::fromUtf8(offered.shown), QString::fromLatin1(launchNoticeWord(offered.notice))));
    return choices;
}

QString OverlaySettings::problem() const
{
    return lastProblem;
}

void OverlaySettings::readAgain()
{
    if (settings.takeOutsideChange())
        emit changed();
}

void OverlaySettings::save()
{
    lastProblem = settings.save() ? QString()
                                  : QStringLiteral("The overlay's settings could not be written to ") + QString::fromStdString(ConfigSerializer::getBaseConfigDir())
                                        + QStringLiteral("/settings.conf.");
    emit changed();
}
