#ifndef APP_TEST_MADE_UP_DESKTOP_HPP_INCLUDED
#define APP_TEST_MADE_UP_DESKTOP_HPP_INCLUDED

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusVariant>
#include <QDBusVirtualObject>
#include <QFile>
#include <QMap>
#include <QProcess>
#include <QStandardPaths>
#include <QThread>
#include <QVariantMap>

#include <atomic>

struct ShareOfEach
{
    double red   = 0;
    double green = 0;
    double blue  = 0;
};
Q_DECLARE_METATYPE(ShareOfEach)

inline QDBusArgument& operator<<(QDBusArgument& argument, const ShareOfEach& colour)
{
    argument.beginStructure();
    argument << colour.red << colour.green << colour.blue;
    argument.endStructure();
    return argument;
}

inline const QDBusArgument& operator>>(const QDBusArgument& argument, ShareOfEach& colour)
{
    argument.beginStructure();
    argument >> colour.red >> colour.green >> colour.blue;
    argument.endStructure();
    return argument;
}

class MadeUpDesktop : public QDBusVirtualObject
{
public:
    explicit MadeUpDesktop(const QString& folder)
    {
        const QString daemon = QStandardPaths::findExecutable(QStringLiteral("dbus-daemon"));
        QFile         rules(folder + QStringLiteral("/bus.conf"));
        if (daemon.isEmpty() || !rules.open(QIODevice::WriteOnly))
            return;
        rules.write("<busconfig><type>session</type><listen>unix:tmpdir=/tmp</listen><auth>EXTERNAL</auth><policy context=\"default\">"
                    "<allow send_destination=\"*\"/><allow receive_sender=\"*\"/><allow own=\"*\"/></policy></busconfig>");
        rules.close();
        bus.start(daemon, {QStringLiteral("--config-file=") + rules.fileName(), QStringLiteral("--print-address"), QStringLiteral("--nofork")});
        if (!bus.waitForReadyRead(5000))
            return;
        address = QString::fromLocal8Bit(bus.readLine()).trimmed();
        qputenv("DBUS_SESSION_BUS_ADDRESS", address.toLocal8Bit());
        qDBusRegisterMetaType<ShareOfEach>();
        qDBusRegisterMetaType<QMap<QString, QVariantMap>>();
        moveToThread(&own);
        own.start();
    }

    ~MadeUpDesktop() override
    {
        own.quit();
        own.wait();
        bus.kill();
        bus.waitForFinished();
    }

    bool hasABus() const
    {
        return !address.isEmpty();
    }

    void open()
    {
        inItsThread([this] {
            connection = QDBusConnection::connectToBus(address, QStringLiteral("made-up desktop"));
            connection.registerVirtualObject(QStringLiteral("/org/freedesktop/portal/desktop"), this);
            connection.registerService(QStringLiteral("org.freedesktop.portal.Desktop"));
        });
    }

    void has(const QString& key, const QVariant& value)
    {
        inItsThread([&] { settings.insert(key, value); });
    }

    void changesTo(const QString& key, const QVariant& value)
    {
        has(key, value);
        inItsThread([&] {
            QDBusMessage said = QDBusMessage::createSignal(QStringLiteral("/org/freedesktop/portal/desktop"), QStringLiteral("org.freedesktop.portal.Settings"),
                                                           QStringLiteral("SettingChanged"));
            said << QStringLiteral("org.freedesktop.appearance") << key << QVariant::fromValue(QDBusVariant(value));
            connection.send(said);
        });
    }

    std::atomic<int> answersAfterMilliseconds = 0;

    QString introspect(const QString&) const override
    {
        return {};
    }

    bool handleMessage(const QDBusMessage& message, const QDBusConnection& asked) override
    {
        if (message.member() != QLatin1String("ReadAll"))
            return false;
        QThread::msleep(static_cast<unsigned long>(answersAfterMilliseconds.load()));
        const QMap<QString, QVariantMap> spaces = {{QStringLiteral("org.freedesktop.appearance"), settings}};
        return asked.send(message.createReply(QVariant::fromValue(spaces)));
    }

private:
    template <typename Work>
    void inItsThread(Work work)
    {
        QMetaObject::invokeMethod(this, work, Qt::BlockingQueuedConnection);
    }

    QThread         own;
    QProcess        bus;
    QString         address;
    QVariantMap     settings;
    QDBusConnection connection = QDBusConnection(QString());
};

#endif
