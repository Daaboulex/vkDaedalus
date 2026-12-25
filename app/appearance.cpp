#include "appearance.hpp"

#include "control_style.hpp"

#include <KColorScheme>
#include <KColorUtils>
#include <KConfig>
#include <KConfigGroup>
#include <KSharedConfig>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPalette>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleHints>

#include <algorithm>
#include <optional>

namespace
{
    const QString ofTheDesktop = QStringLiteral("desktop");
    const QString ofTheScheme  = QStringLiteral("scheme");
    const QString purpleName   = QStringLiteral("breeze-purple");
    const QColor  breezePurple(0x9b, 0x59, 0xb6);

    constexpr double fadedTextAtHighContrast = 0.9;

    const QStringList colourSets = {QStringLiteral("Colors:View"),      QStringLiteral("Colors:Window"),        QStringLiteral("Colors:Button"),
                                    QStringLiteral("Colors:Selection"), QStringLiteral("Colors:Tooltip"),       QStringLiteral("Colors:Complementary"),
                                    QStringLiteral("Colors:Header")};

    QColor over(const QColor& top, const QColor& under, qreal share)
    {
        const auto mixed = [share](float a, float b) { return static_cast<float>(a * share + b * (1 - share)); };
        return QColor::fromRgbF(mixed(top.redF(), under.redF()), mixed(top.greenF(), under.greenF()), mixed(top.blueF(), under.blueF()));
    }

    QString colourSchemeFile(const QString& name)
    {
        return QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("color-schemes/") + name + QStringLiteral(".colors"));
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

    void strengthened(KConfig& scheme)
    {
        for (const QString& set : colourSets)
        {
            if (!scheme.hasGroup(set))
                continue;
            KConfigGroup group = scheme.group(set);
            const QColor text  = group.readEntry("ForegroundNormal", QColor());
            const QColor under = group.readEntry("BackgroundNormal", QColor());
            if (text.isValid() && under.isValid())
                group.writeEntry("ForegroundInactive", over(text, under, fadedTextAtHighContrast));
        }
    }

    QVariantMap choice(const QString& text, const QString& value)
    {
        return {{QStringLiteral("text"), text}, {QStringLiteral("value"), value}};
    }
}

Appearance::Appearance(Files files, bool desktopKeepsColours, QObject* parent)
    : QObject(parent), files(std::move(files)), desktopKeepsColours(desktopKeepsColours)
{
    const QSettings settings(this->files.settings, QSettings::IniFormat);
    chosenColours  = settings.value(QStringLiteral("colours"), ofTheDesktop).toString();
    chosenAccent   = settings.value(QStringLiteral("accent"), purpleName).toString();
    chosenControls = settings.value(QStringLiteral("controls"), ControlStyles::followDesktop).toString();
    shownControls  = chosenControls;
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, &Appearance::apply);
}

QString Appearance::colours() const
{
    return chosenColours;
}

void Appearance::setColours(const QString& colours)
{
    choose(chosenColours, QStringLiteral("colours"), colours);
}

QVariantList Appearance::colourChoices() const
{
    QMap<QString, QString> named;
    for (const QString& folder : QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, QStringLiteral("color-schemes"), QStandardPaths::LocateDirectory))
        for (const QFileInfo& file : QDir(folder).entryInfoList({QStringLiteral("*.colors")}, QDir::Files, QDir::Name))
        {
            const QString name = file.completeBaseName();
            if (!named.contains(name))
                named.insert(name, KConfig(file.filePath(), KConfig::SimpleConfig).group(QStringLiteral("General")).readEntry("Name", name));
        }
    named.insert(QFileInfo(files.light).completeBaseName(), QStringLiteral("Breeze Light"));
    named.insert(QFileInfo(files.dark).completeBaseName(), QStringLiteral("Breeze Dark"));

    QVariantList choices;
    for (auto scheme = named.cbegin(); scheme != named.cend(); ++scheme)
        choices.append(choice(scheme.value(), scheme.key()));
    std::ranges::sort(choices, [](const QVariant& a, const QVariant& b) {
        const QString text = QStringLiteral("text");
        return a.toMap().value(text).toString().localeAwareCompare(b.toMap().value(text).toString()) < 0;
    });
    choices.prepend(choice(QStringLiteral("Follow the desktop"), ofTheDesktop));
    return choices;
}

QString Appearance::accent() const
{
    return chosenAccent;
}

void Appearance::setAccent(const QString& accent)
{
    if (accent == ofTheScheme || accent == purpleName || QColor::isValidColorName(accent))
        choose(chosenAccent, QStringLiteral("accent"), accent);
}

QColor Appearance::shownAccent() const
{
    return accentShown;
}

QString Appearance::controls() const
{
    return chosenControls;
}

void Appearance::setControls(const QString& controls)
{
    choose(chosenControls, QStringLiteral("controls"), controls);
}

bool Appearance::controlsWait() const
{
    return chosenControls != shownControls;
}

void Appearance::follow(const DesktopWishes& wished)
{
    wishes = wished;
    apply();
}

void Appearance::openAgain()
{
    if (QProcess::startDetached(QCoreApplication::applicationFilePath(), {QStringLiteral("--page"), QStringLiteral("settings")}))
        QCoreApplication::quit();
}

void Appearance::choose(QString& kept, const QString& key, const QString& value)
{
    if (value == kept)
        return;
    kept = value;
    QSettings(files.settings, QSettings::IniFormat).setValue(key, value);
    apply();
}

QString Appearance::schemeFile() const
{
    if (chosenColours == QFileInfo(files.light).completeBaseName())
        return files.light;
    if (chosenColours == QFileInfo(files.dark).completeBaseName())
        return files.dark;
    if (const QString installed = chosenColours == ofTheDesktop ? QString() : colourSchemeFile(chosenColours); !installed.isEmpty())
        return installed;
    const bool dark = wishes.dark.value_or(QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark);
    return dark ? files.dark : files.light;
}

void Appearance::apply()
{
    const KSharedConfigPtr desktop = KSharedConfig::openConfig(QStringLiteral("kdeglobals"));
    desktop->reparseConfiguration();
    const bool            ofPlasma = desktopKeepsColours && chosenColours == ofTheDesktop && desktop->hasGroup(QStringLiteral("Colors:Window"));
    std::optional<QColor> accent;
    if (chosenAccent == purpleName)
        accent = breezePurple;
    else if (chosenAccent != ofTheScheme)
        accent = QColor(chosenAccent);
    else if (!ofPlasma && chosenColours == ofTheDesktop)
        accent = wishes.accent;

    QDir().mkpath(QFileInfo(files.scheme).absolutePath());
    QFile::remove(files.scheme);
    {
        KConfig scheme(files.scheme, KConfig::SimpleConfig);
        if (ofPlasma)
        {
            for (const QString& group : desktop->groupList())
                if (group.startsWith(QLatin1String("Color")) || group == QLatin1String("WM") || group == QLatin1String("KDE"))
                    desktop->group(group).copyTo(&scheme);
        }
        else
            KConfig(schemeFile(), KConfig::SimpleConfig).copyTo(files.scheme, &scheme);
        if (accent)
            accented(scheme, *accent);
        if (wishes.highContrast)
            strengthened(scheme);
    }
    const KSharedConfigPtr shown = KSharedConfig::openConfig(files.scheme, KConfig::SimpleConfig);
    shown->reparseConfiguration();
    KSharedConfig::openConfig(files.scheme)->reparseConfiguration();
    accentShown = KColorScheme(QPalette::Active, KColorScheme::View, shown).decoration(KColorScheme::FocusColor).color();
    qApp->setProperty("KDE_COLOR_SCHEME_PATH", files.scheme);
    qApp->setPalette(KColorScheme::createApplicationPalette(shown));
    emit changed();
}
