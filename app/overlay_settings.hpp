#ifndef APP_OVERLAY_SETTINGS_HPP_INCLUDED
#define APP_OVERLAY_SETTINGS_HPP_INCLUDED

#include "settings_manager.hpp"

#include <QColor>
#include <QObject>
#include <QString>
#include <QVariantList>

class OverlaySettings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString key READ key WRITE setKey NOTIFY changed)
    Q_PROPERTY(QString keyShown READ keyShown NOTIFY changed)
    Q_PROPERTY(QVariantList keyChoices READ keyChoices NOTIFY changed)
    Q_PROPERTY(QString colours READ colours WRITE setColours NOTIFY changed)
    Q_PROPERTY(QVariantList colourChoices READ colourChoices CONSTANT)
    Q_PROPERTY(bool ownAccent READ ownAccent NOTIFY changed)
    Q_PROPERTY(QColor accent READ accent WRITE setAccent NOTIFY changed)
    Q_PROPERTY(QString hud READ hud WRITE setHud NOTIFY changed)
    Q_PROPERTY(QVariantList hudChoices READ hudChoices NOTIFY changed)
    Q_PROPERTY(QString notice READ notice WRITE setNotice NOTIFY changed)
    Q_PROPERTY(QVariantList noticeChoices READ noticeChoices CONSTANT)
    Q_PROPERTY(QString problem READ problem NOTIFY changed)

public:
    explicit OverlaySettings(QObject* parent = nullptr);

    QString      key() const;
    void         setKey(const QString& key);
    QString      keyShown() const;
    QVariantList keyChoices() const;
    QString      colours() const;
    void         setColours(const QString& colours);
    QVariantList colourChoices() const;
    bool         ownAccent() const;
    QColor       accent() const;
    void         setAccent(const QColor& accent);
    QString      hud() const;
    void         setHud(const QString& hud);
    QVariantList hudChoices() const;
    QString      notice() const;
    void         setNotice(const QString& notice);
    QVariantList noticeChoices() const;
    QString      problem() const;
public slots:
    void useSchemeAccent();
    void readAgain();

signals:
    void changed();

private:
    void save();

    vkBasalt::SettingsManager settings;
    QString                   lastProblem;
};

#endif
