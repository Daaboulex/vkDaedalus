#include "desktop_portal.hpp"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

namespace
{
    const QString service    = QStringLiteral("org.freedesktop.portal.Desktop");
    const QString object     = QStringLiteral("/org/freedesktop/portal/desktop");
    const QString settings   = QStringLiteral("org.freedesktop.portal.Settings");
    const QString appearance = QStringLiteral("org.freedesktop.appearance");

    constexpr int  startWaitMilliseconds = 500;
    constexpr uint prefersDark           = 1;
    constexpr uint prefersLight          = 2;
    constexpr uint higherContrast        = 1;

    QDBusMessage readAll()
    {
        QDBusMessage call = QDBusMessage::createMethodCall(service, object, settings, QStringLiteral("ReadAll"));
        call << QStringList{appearance};
        return call;
    }

    std::optional<QColor> colourIn(const QVariant& value)
    {
        if (!value.canConvert<QDBusArgument>())
            return std::nullopt;
        const QDBusArgument parts = value.value<QDBusArgument>();
        if (parts.currentSignature() != QLatin1String("(ddd)"))
            return std::nullopt;
        double red = -1, green = -1, blue = -1;
        parts.beginStructure();
        parts >> red >> green >> blue;
        parts.endStructure();
        const auto isShare = [](double share) { return share >= 0 && share <= 1; };
        if (!isShare(red) || !isShare(green) || !isShare(blue))
            return std::nullopt;
        return QColor::fromRgbF(static_cast<float>(red), static_cast<float>(green), static_cast<float>(blue));
    }
}

DesktopPortal::DesktopPortal(QObject* parent) : QObject(parent)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.connect(service, object, settings, QStringLiteral("SettingChanged"), this, SLOT(settingChanged(QString, QString, QDBusVariant)));
    const QDBusMessage reply = bus.call(readAll(), QDBus::Block, startWaitMilliseconds);
    if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty())
        takeAll(reply.arguments().constFirst());
    else if (QDBusError(reply).type() == QDBusError::NoReply)
    {
        auto* late = new QDBusPendingCallWatcher(bus.asyncCall(readAll()), this);
        connect(late, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher* answered) {
            if (const QDBusMessage answer = answered->reply(); answer.type() == QDBusMessage::ReplyMessage && !answer.arguments().isEmpty())
            {
                takeAll(answer.arguments().constFirst());
                emit changed();
            }
            answered->deleteLater();
        });
    }
}

const DesktopWishes& DesktopPortal::wishes() const
{
    return stated;
}

void DesktopPortal::settingChanged(const QString& space, const QString& key, const QDBusVariant& value)
{
    if (space != appearance)
        return;
    take(key, value.variant());
    emit changed();
}

void DesktopPortal::take(const QString& key, const QVariant& value)
{
    if (key == QLatin1String("color-scheme"))
    {
        const uint scheme = value.toUInt();
        stated.dark       = scheme == prefersDark ? std::optional(true) : scheme == prefersLight ? std::optional(false) : std::nullopt;
    }
    else if (key == QLatin1String("accent-color"))
        stated.accent = colourIn(value);
    else if (key == QLatin1String("contrast"))
        stated.highContrast = value.toUInt() == higherContrast;
}

void DesktopPortal::takeAll(const QVariant& settingsOfSpaces)
{
    if (!settingsOfSpaces.canConvert<QDBusArgument>())
        return;
    const QDBusArgument spaces = settingsOfSpaces.value<QDBusArgument>();
    if (spaces.currentSignature() != QLatin1String("a{sa{sv}}"))
        return;
    QMap<QString, QVariantMap> read;
    spaces >> read;
    const QVariantMap ofAppearance = read.value(appearance);
    for (auto setting = ofAppearance.cbegin(); setting != ofAppearance.cend(); ++setting)
        take(setting.key(), setting.value());
}
