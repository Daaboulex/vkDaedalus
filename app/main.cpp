#include "appearance.hpp"
#include "games_model.hpp"
#include "profiles_model.hpp"

#include <KIconTheme>

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>

int main(int argc, char** argv)
{
    KIconTheme::initTheme();
    QApplication application(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("vkdaedalus"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("vkDaedalus"));
    QGuiApplication::setDesktopFileName(QStringLiteral("io.github.daaboulex.vkdaedalus"));
    QGuiApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral("io.github.daaboulex.vkdaedalus"), QIcon(QStringLiteral(":/icons/vkdaedalus.svg"))));

    QCommandLineParser arguments;
    arguments.addHelpOption();
    const QCommandLineOption picture(QStringLiteral("picture"), QStringLiteral("Save the window as a picture and leave."), QStringLiteral("file"));
    const QCommandLineOption page(QStringLiteral("page"), QStringLiteral("The page to open: games, profiles or settings."), QStringLiteral("name"),
                                  QStringLiteral("games"));
    arguments.addOptions({picture, page});
    arguments.process(application);

    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
        QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));

    Appearance appearance(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/vkdaedalus/application.conf"),
                          QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/vkdaedalus/application.colors"),
                          QStringLiteral(BREEZE_LIGHT_SCHEME), QStringLiteral(BREEZE_DARK_SCHEME));
    appearance.apply();

    GamesModel    games(vkBasalt::gamesEnvironmentOfProcess());
    ProfilesModel profiles;

    QObject::connect(&games, &GamesModel::profileRun, &profiles, &ProfilesModel::list);
    QObject::connect(&profiles, &ProfilesModel::changed, &games, &GamesModel::list);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("appearance"), &appearance);
    engine.rootContext()->setContextProperty(QStringLiteral("games"), &games);
    engine.rootContext()->setContextProperty(QStringLiteral("profiles"), &profiles);
    engine.rootContext()->setContextProperty(QStringLiteral("firstPage"), arguments.value(page));
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    if (arguments.isSet(picture))
    {
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
        if (!window)
            return 1;
        const QString file = arguments.value(picture);
        QTimer::singleShot(1500, window, [window, file] {
            const bool saved = window->grabWindow().save(file);
            QCoreApplication::exit(saved ? 0 : 1);
        });
    }
    return QApplication::exec();
}
