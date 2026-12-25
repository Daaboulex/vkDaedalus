#ifndef APP_APPEARANCE_HPP_INCLUDED
#define APP_APPEARANCE_HPP_INCLUDED

#include "desktop_portal.hpp"

#include <QColor>
#include <QObject>
#include <QString>
#include <QVariantList>

class Appearance : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString colours READ colours WRITE setColours NOTIFY changed)
    Q_PROPERTY(QVariantList colourChoices READ colourChoices CONSTANT)
    Q_PROPERTY(QString accent READ accent WRITE setAccent NOTIFY changed)
    Q_PROPERTY(QColor shownAccent READ shownAccent NOTIFY changed)
    Q_PROPERTY(QString controls READ controls WRITE setControls NOTIFY changed)
    Q_PROPERTY(bool controlsWait READ controlsWait NOTIFY changed)

public:
    struct Files
    {
        QString settings;
        QString scheme;
        QString light;
        QString dark;
    };

    explicit Appearance(Files files, bool desktopKeepsColours, QObject* parent = nullptr);

    QString      colours() const;
    void         setColours(const QString& colours);
    QVariantList colourChoices() const;
    QString      accent() const;
    void         setAccent(const QString& accent);
    QColor       shownAccent() const;
    QString      controls() const;
    void         setControls(const QString& controls);
    bool         controlsWait() const;
    void         follow(const DesktopWishes& wished);
public slots:
    void openAgain();

signals:
    void changed();

private:
    void    choose(QString& kept, const QString& key, const QString& value);
    QString schemeFile() const;
    void    apply();

    Files         files;
    bool          desktopKeepsColours;
    DesktopWishes wishes;
    QColor        accentShown;
    QString       chosenColours;
    QString       chosenAccent;
    QString       chosenControls;
    QString       shownControls;
};

#endif
