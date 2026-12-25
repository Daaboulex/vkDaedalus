#ifndef APP_APPEARANCE_HPP_INCLUDED
#define APP_APPEARANCE_HPP_INCLUDED

#include <QColor>
#include <QObject>
#include <QString>

class Appearance : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString accent READ accent WRITE setAccent NOTIFY accentChanged)
    Q_PROPERTY(QColor ownAccent READ ownAccent CONSTANT)
    Q_PROPERTY(QColor customAccent READ customAccent NOTIFY accentChanged)

public:
    explicit Appearance(QString settingsFile, QString schemeFile, QString lightScheme, QString darkScheme, QObject* parent = nullptr);

    QString accent() const;
    void    setAccent(const QString& accent);
    QColor  ownAccent() const;
    QColor  customAccent() const;
public slots:
    void apply();

signals:
    void accentChanged();

private:
    QString settingsFile;
    QString schemeFile;
    QString lightScheme;
    QString darkScheme;
    QString chosen;
};

#endif
