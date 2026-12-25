#ifndef APP_DESKTOP_PORTAL_HPP_INCLUDED
#define APP_DESKTOP_PORTAL_HPP_INCLUDED

#include <QColor>
#include <QDBusVariant>
#include <QObject>
#include <QString>

#include <optional>

struct DesktopWishes
{
    std::optional<bool>   dark;
    std::optional<QColor> accent;
    bool                  highContrast = false;
};

class DesktopPortal : public QObject
{
    Q_OBJECT

public:
    explicit DesktopPortal(QObject* parent = nullptr);

    const DesktopWishes& wishes() const;

signals:
    void changed();

private slots:
    void settingChanged(const QString& space, const QString& key, const QDBusVariant& value);

private:
    void take(const QString& key, const QVariant& value);
    void takeAll(const QVariant& settings);

    DesktopWishes stated;
};

#endif
