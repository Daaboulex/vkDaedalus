#ifndef APP_CONTROL_STYLE_HPP_INCLUDED
#define APP_CONTROL_STYLE_HPP_INCLUDED

#include "desktop_sheet.hpp"

#include <QObject>
#include <QString>

#include <map>

class QQmlEngine;

class Sheet : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int radius READ radius CONSTANT)
    Q_PROPERTY(int nested READ nested CONSTANT)
    Q_PROPERTY(int height READ height CONSTANT)
    Q_PROPERTY(int padding READ padding CONSTANT)
    Q_PROPERTY(int buttonPadding READ buttonPadding CONSTANT)
    Q_PROPERTY(int spacing READ spacing CONSTANT)
    Q_PROPERTY(bool outline READ outline CONSTANT)
    Q_PROPERTY(bool boldButtons READ boldButtons CONSTANT)
    Q_PROPERTY(bool accentedRows READ accentedRows CONSTANT)
    Q_PROPERTY(double strongEdge READ strongEdge CONSTANT)
    Q_PROPERTY(bool highContrast READ highContrast NOTIFY highContrastChanged)

public:
    explicit Sheet(const Shape& shape, QObject* parent = nullptr);

    int    radius() const;
    int    nested() const;
    int    height() const;
    int    padding() const;
    int    buttonPadding() const;
    int    spacing() const;
    bool   outline() const;
    bool   boldButtons() const;
    bool   accentedRows() const;
    double strongEdge() const;
    bool   highContrast() const;
    void   setHighContrast(bool wanted);

signals:
    void highContrastChanged();

private:
    Shape shape;
    bool  high = false;
};

struct ControlStyles
{
    static const QString followDesktop;
    static const QString plain;

    static ControlStyles shipped();

    const DesktopSheet* sheetOf(const QString& choice, const QString& currentDesktop) const;

    std::map<QString, DesktopSheet> sheets;
};

void useControlStyle(const DesktopSheet* sheet, QQmlEngine& engine, Sheet& own);

#endif
