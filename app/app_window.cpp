#include "app_window.hpp"

#include "config_serializer.hpp"

#include <QQmlContext>
#include <QQuickWindow>
#include <QStandardPaths>

namespace
{
    QString ownFile(QStandardPaths::StandardLocation folder, const char* name)
    {
        return QStandardPaths::writableLocation(folder) + QStringLiteral("/vkdaedalus/") + QLatin1String(name);
    }

    bool desktopKeepsColours(const DesktopSheet* sheet)
    {
        return !sheet || !sheet->style.empty();
    }
}

AppWindow::AppWindow(const QString& firstPage, const vkBasalt::GamesEnvironment& environment)
    : desktop(qEnvironmentVariable("XDG_CURRENT_DESKTOP")), styles(ControlStyles::shipped()),
      appearance({ownFile(QStandardPaths::GenericConfigLocation, "application.conf"), ownFile(QStandardPaths::GenericCacheLocation, "application.colors"),
                  QStringLiteral(BREEZE_LIGHT_SCHEME), QStringLiteral(BREEZE_DARK_SCHEME)},
                 desktopKeepsColours(styles.sheetOf(ControlStyles::followDesktop, desktop))),
      shown(styles.sheetOf(appearance.controls(), desktop)), sheet(shown ? shown->shape : Shape{}), games(environment)
{
    const auto followDesktop = [this] {
        sheet.setHighContrast(portal.wishes().highContrast);
        appearance.follow(portal.wishes());
    };
    QObject::connect(&portal, &DesktopPortal::changed, &appearance, followDesktop);
    followDesktop();
    QObject::connect(&games, &GamesModel::profileRun, &profiles, &ProfilesModel::list);
    QObject::connect(&profiles, &ProfilesModel::changed, &games, &GamesModel::list);

    useControlStyle(shown, engine, sheet);
    QQmlContext* const names = engine.rootContext();
    names->setContextProperty(QStringLiteral("overlayKey"), QString::fromStdString(vkBasalt::ConfigSerializer::loadSettings().overlayKey));
    names->setContextProperty(QStringLiteral("appearance"), &appearance);
    names->setContextProperty(QStringLiteral("games"), &games);
    names->setContextProperty(QStringLiteral("profiles"), &profiles);
    names->setContextProperty(QStringLiteral("firstPage"), firstPage);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
}

QQuickWindow* AppWindow::window() const
{
    return engine.rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
}
