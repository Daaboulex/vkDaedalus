#include "app_window.hpp"

#include <KIconTheme>

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>
#include <QImage>
#include <QQuickWindow>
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

    const AppWindow     app(arguments.value(page), vkBasalt::gamesEnvironmentOfProcess());
    QQuickWindow* const window = app.window();
    if (!window)
        return 1;

    if (arguments.isSet(picture))
    {
        const QString file = arguments.value(picture);
        QTimer::singleShot(1500, window, [window, file] {
            const bool saved = window->grabWindow().save(file);
            QCoreApplication::exit(saved ? 0 : 1);
        });
    }
    return QApplication::exec();
}
