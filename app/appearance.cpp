#include "appearance.hpp"

#include <KColorScheme>
#include <KColorUtils>
#include <KConfig>
#include <KConfigGroup>
#include <KSharedConfig>

#include <QApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QPalette>
#include <QSettings>
#include <QStyleHints>

#include <optional>

namespace
{
    const QString desktopAccent = QStringLiteral("desktop");
    const QString ownAccentName = QStringLiteral("breeze-purple");
    const QColor  breezePurple(0x9b, 0x59, 0xb6);

    const QStringList colourSets = {QStringLiteral("Colors:View"),      QStringLiteral("Colors:Window"),        QStringLiteral("Colors:Button"),
                                    QStringLiteral("Colors:Selection"), QStringLiteral("Colors:Tooltip"),       QStringLiteral("Colors:Complementary"),
                                    QStringLiteral("Colors:Header")};

    QColor over(QColor top, const QColor& under, qreal share)
    {
        return QColor::fromRgbF(top.redF() * share + under.redF() * (1 - share), top.greenF() * share + under.greenF() * (1 - share),
                                top.blueF() * share + under.blueF() * (1 - share));
    }

    std::optional<QColor> portalAccent()
    {
        QDBusMessage call = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.portal.Desktop"), QStringLiteral("/org/freedesktop/portal/desktop"),
                                                           QStringLiteral("org.freedesktop.portal.Settings"), QStringLiteral("ReadOne"));
        call << QStringLiteral("org.freedesktop.appearance") << QStringLiteral("accent-color");
        const QDBusMessage reply = QDBusConnection::sessionBus().call(call, QDBus::Block, 500);
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
            return std::nullopt;
        const QVariant value = reply.arguments().constFirst().value<QDBusVariant>().variant();
        if (!value.canConvert<QDBusArgument>())
            return std::nullopt;
        const QDBusArgument parts = value.value<QDBusArgument>();
        double              red = -1, green = -1, blue = -1;
        parts.beginStructure();
        parts >> red >> green >> blue;
        parts.endStructure();
        if (red < 0 || red > 1 || green < 0 || green > 1 || blue < 0 || blue > 1)
            return std::nullopt;
        return QColor::fromRgbF(red, green, blue);
    }

    void accented(KConfig& scheme, const QColor& accent)
    {
        const QColor view   = scheme.group(QStringLiteral("Colors:View")).readEntry("BackgroundNormal", QColor());
        const QColor button = scheme.group(QStringLiteral("Colors:Button")).readEntry("BackgroundNormal", QColor());
        for (const QString& set : colourSets)
        {
            if (!scheme.hasGroup(set))
                continue;
            KConfigGroup group      = scheme.group(set);
            const QColor background = group.readEntry("BackgroundNormal", QColor());
            QColor       link       = accent;
            if (KColorUtils::contrastRatio(background, link) < 5.0)
                link = KColorUtils::luma(link) > KColorUtils::luma(background) ? KColorUtils::lighten(link) : KColorUtils::darken(link);
            group.writeEntry("ForegroundActive", accent);
            group.writeEntry("ForegroundLink", link);
            group.writeEntry("DecorationFocus", accent);
            group.writeEntry("DecorationHover", accent);
        }
        KConfigGroup selection  = scheme.group(QStringLiteral("Colors:Selection"));
        const QColor selected   = over(accent, view, 0.7);
        const QColor onSelected = KColorUtils::contrastRatio(selected, Qt::white) < 4.5 ? QColor(Qt::black) : QColor(Qt::white);
        selection.writeEntry("BackgroundNormal", selected);
        selection.writeEntry("BackgroundAlternate", selected);
        selection.writeEntry("ForegroundNormal", onSelected);
        selection.writeEntry("ForegroundInactive", over(onSelected, selected, 0.6));
        scheme.group(QStringLiteral("Colors:Button")).writeEntry("BackgroundAlternate", over(accent, button, 0.7));
    }
}

Appearance::Appearance(QString settingsFile, QString schemeFile, QString lightScheme, QString darkScheme, QObject* parent)
    : QObject(parent),
      settingsFile(std::move(settingsFile)),
      schemeFile(std::move(schemeFile)),
      lightScheme(std::move(lightScheme)),
      darkScheme(std::move(darkScheme))
{
    chosen = QSettings(this->settingsFile, QSettings::IniFormat).value(QStringLiteral("accent"), ownAccentName).toString();
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &Appearance::apply);
}

QString Appearance::accent() const
{
    return chosen;
}

void Appearance::setAccent(const QString& accent)
{
    if (accent == chosen)
        return;
    if (accent != desktopAccent && accent != ownAccentName && !QColor::isValidColorName(accent))
        return;
    chosen = accent;
    QSettings(settingsFile, QSettings::IniFormat).setValue(QStringLiteral("accent"), chosen);
    apply();
    emit accentChanged();
}

QColor Appearance::ownAccent() const
{
    return breezePurple;
}

QColor Appearance::customAccent() const
{
    return chosen != desktopAccent && chosen != ownAccentName ? QColor(chosen) : QColor();
}

void Appearance::apply()
{
    const KSharedConfigPtr desktop    = KSharedConfig::openConfig(QStringLiteral("kdeglobals"));
    const bool             hasDesktop = desktop->hasGroup(QStringLiteral("Colors:Window"));
    std::optional<QColor>  accent;
    if (chosen == ownAccentName)
        accent = breezePurple;
    else if (chosen != desktopAccent)
        accent = QColor(chosen);
    else if (!hasDesktop)
        accent = portalAccent();

    if (hasDesktop && !accent)
    {
        qApp->setProperty("KDE_COLOR_SCHEME_PATH", QVariant());
        qApp->setPalette(KColorScheme::createApplicationPalette(desktop));
        return;
    }

    QDir().mkpath(QFileInfo(schemeFile).absolutePath());
    QFile::remove(schemeFile);
    {
        KConfig scheme(schemeFile, KConfig::SimpleConfig);
        if (hasDesktop)
        {
            for (const QString& set : colourSets)
                if (desktop->hasGroup(set))
                    desktop->group(set).copyTo(&scheme);
            if (desktop->hasGroup(QStringLiteral("WM")))
                desktop->group(QStringLiteral("WM")).copyTo(&scheme);
        }
        else
        {
            const bool dark = QGuiApplication::styleHints()->colorScheme() != Qt::ColorScheme::Light;
            KConfig(dark ? darkScheme : lightScheme, KConfig::SimpleConfig).copyTo(schemeFile, &scheme);
        }
        if (accent)
            accented(scheme, *accent);
        scheme.syncNow();
    }
    qApp->setProperty("KDE_COLOR_SCHEME_PATH", schemeFile);
    qApp->setPalette(KColorScheme::createApplicationPalette(KSharedConfig::openConfig(schemeFile, KConfig::SimpleConfig)));
}
