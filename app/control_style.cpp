#include "control_style.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQmlEngine>
#include <QQuickStyle>
#include <QtQml>

namespace
{
    constexpr const char* ownStyle     = "io.github.daaboulex.vkdaedalus.style";
    constexpr double      strongEdges  = 0.5;
    const QString         colourPlugin = QStringLiteral("org.kde.desktop");
}

const QString ControlStyles::followDesktop = QStringLiteral("desktop");
const QString ControlStyles::plain         = QStringLiteral("plain");

Sheet::Sheet(const Shape& shape, QObject* parent) : QObject(parent), shape(shape)
{
}

int Sheet::radius() const
{
    return shape.radius;
}

int Sheet::nested() const
{
    return shape.radius > 0 ? shape.radius + shape.spacing : 0;
}

int Sheet::height() const
{
    return shape.height;
}

int Sheet::padding() const
{
    return shape.padding;
}

int Sheet::buttonPadding() const
{
    return shape.buttonPadding;
}

int Sheet::spacing() const
{
    return shape.spacing;
}

bool Sheet::outline() const
{
    return shape.outline;
}

bool Sheet::boldButtons() const
{
    return shape.boldButtons;
}

bool Sheet::accentedRows() const
{
    return shape.accentedRows;
}

double Sheet::strongEdge() const
{
    return strongEdges;
}

bool Sheet::highContrast() const
{
    return high;
}

void Sheet::setHighContrast(bool wanted)
{
    if (wanted == high)
        return;
    high = wanted;
    emit highContrastChanged();
}

ControlStyles ControlStyles::shipped()
{
    ControlStyles styles;
    const QDir    folder(QStringLiteral(":/sheets"));
    for (const QString& name : folder.entryList({QStringLiteral("*.conf")}, QDir::Files, QDir::Name))
    {
        QFile       file(folder.filePath(name));
        std::string problem;
        if (!file.open(QIODevice::ReadOnly))
            qFatal("%s cannot be read", qPrintable(name));
        const std::optional<DesktopSheet> sheet = desktopSheetFrom(file.readAll().toStdString(), problem);
        if (!sheet)
            qFatal("%s: %s", qPrintable(name), problem.c_str());
        styles.sheets.emplace(QFileInfo(name).completeBaseName(), *sheet);
    }
    return styles;
}

const DesktopSheet* ControlStyles::sheetOf(const QString& choice, const QString& currentDesktop) const
{
    if (const auto chosen = sheets.find(choice); chosen != sheets.end())
        return &chosen->second;
    if (choice == plain)
        return nullptr;
    for (const QString& running : currentDesktop.split(QLatin1Char(':')))
        for (const auto& [name, sheet] : sheets)
            if (serves(sheet, running.toStdString()))
                return &sheet;
    return nullptr;
}

void useControlStyle(const DesktopSheet* sheet, QQmlEngine& engine, Sheet& own)
{
    // why: Kirigami looks for the plugin that reads the colour scheme under the style's name and has none for ours
    engine.setProperty("_kirigamiTheme", colourPlugin);
    qmlRegisterSingletonInstance(ownStyle, 1, 0, "Sheet", &own);
    if (!qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
        return;
    if (sheet && !sheet->style.empty())
    {
        QQuickStyle::setStyle(QString::fromStdString(sheet->style));
        return;
    }
    QQuickStyle::setStyle(QString::fromLatin1(ownStyle));
    QQuickStyle::setFallbackStyle(QStringLiteral("Fusion"));
}
