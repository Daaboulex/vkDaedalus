#include "../app_window.hpp"
#include "made_up_desktop.hpp"
#include "made_up_library.hpp"

#include <KIconTheme>

#include <QApplication>
#include <QImage>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QTest>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <optional>

namespace
{
    QStringList messages;

    void keepMessage(QtMsgType type, const QMessageLogContext&, const QString& text)
    {
        if (type != QtDebugMsg && type != QtInfoMsg)
            messages.append(text);
    }

    QQuickItem* firstUnder(QQuickItem* item, const std::function<bool(QQuickItem*)>& wanted)
    {
        if (!item->isVisible())
            return nullptr;
        if (wanted(item))
            return item;
        const QList<QQuickItem*> children = item->childItems();
        for (auto child = children.crbegin(); child != children.crend(); ++child)
            if (QQuickItem* found = firstUnder(*child, wanted))
                return found;
        return nullptr;
    }

    QQuickItem* firstShown(const std::function<bool(QQuickItem*)>& wanted)
    {
        const QWindowList windows = QGuiApplication::topLevelWindows();
        for (auto window = windows.crbegin(); window != windows.crend(); ++window)
            if (const auto* shown = qobject_cast<QQuickWindow*>(*window); shown && shown->isVisible())
                if (QQuickItem* found = firstUnder(shown->contentItem(), wanted))
                    return found;
        return nullptr;
    }
}

class WindowTest : public QObject
{
    Q_OBJECT

public:
    WindowTest(const MadeUpLibrary& library, MadeUpDesktop& desktop, QString pictures) : library(library), desktop(desktop), pictures(std::move(pictures))
    {
    }

private slots:
    void initTestCase()
    {
        app.emplace(QStringLiteral("games"), library.environment());
        window = app->window();
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowActive(window));
    }

    void cleanup()
    {
        if (window && !pictures.isEmpty())
            QVERIFY(window->grabWindow().save(pictures + QLatin1Char('/') + QString::fromLatin1(QTest::currentTestFunction()) + QStringLiteral(".png")));
        QCOMPARE(messages, QStringList());
    }

    void theDesktopsColoursAreFollowed()
    {
        if (!desktop.hasABus())
            QSKIP("there is no dbus-daemon in PATH");
        QVERIFY(lightness() < 128);
        desktop.changesTo(QStringLiteral("color-scheme"), 2U);
        QTRY_VERIFY(lightness() > 128);
        desktop.changesTo(QStringLiteral("color-scheme"), 1U);
        QTRY_VERIFY(lightness() < 128);
    }

    void aClickSwitchesAGame()
    {
        click(named("switchOf:steam:1001"));
        QTRY_VERIFY(launchOptions().contains("vkdaedalus-run %command%"));
        QTRY_VERIFY(named("switchOf:steam:1001")->property("checked").toBool());
        QVERIFY(!named("switchOf:steam:1003")->property("checked").toBool());
        click(named("switchOf:steam:1001"));
        QTRY_VERIFY(!launchOptions().contains("vkdaedalus-run"));
        QTRY_VERIFY(!named("switchOf:steam:1001")->property("checked").toBool());
    }

    void theKeyboardSwitchesAGame()
    {
        QVERIFY(tabTo(named("switchOf:steam:1003")));
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(launchOptions().contains("vkdaedalus-run %command%"));
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(!launchOptions().contains("vkdaedalus-run"));
    }

    void aSearchFindsAProgram()
    {
        click(named("searchField"));
        type("cube");
        QTRY_VERIFY(!find("switchOf:steam:1001") && find("profileOf:vkcube"));
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_Delete);
        QTRY_VERIFY(find("switchOf:steam:1001"));
    }

    void switchingAllOnCanBeUndone()
    {
        clickAction("switchAllOn");
        QTRY_VERIFY(named("switchOf:steam:1001")->property("checked").toBool() && named("switchOf:steam:1003")->property("checked").toBool());
        click(saying("Undo"));
        QTRY_VERIFY(!named("switchOf:steam:1001")->property("checked").toBool() && !named("switchOf:steam:1003")->property("checked").toBool());
        QTRY_VERIFY(!launchOptions().contains("vkdaedalus-run"));
    }

    void theKeyboardPicksAProfile()
    {
        QQuickItem* const picker = named("profileOf:vkcube");
        QVERIFY(tabTo(picker));
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_VERIFY(activeProfiles().contains("vkcube=cinematic"));
        QTest::keyClick(window, Qt::Key_Up);
        QTRY_VERIFY(activeProfiles().contains("vkcube=default"));
    }

    void aProfileMadeInAGameIsListed()
    {
        QCOMPARE(shownIn("profileOf:aurora.x86_64"), QStringLiteral("cinematic"));
        const int before = named("profileOf:aurora.x86_64")->property("count").toInt();
        write(library.config / "profiles/zebra.conf", "effects = smaa\n");
        QTest::keyClick(window, Qt::Key_F5);
        QTRY_COMPARE(named("profileOf:aurora.x86_64")->property("count").toInt(), before + 1);
        QCOMPARE(shownIn("profileOf:aurora.x86_64"), QStringLiteral("cinematic"));
        std::filesystem::remove(library.config / "profiles/zebra.conf");
        QTest::keyClick(window, Qt::Key_F5);
        QTRY_COMPARE(named("profileOf:aurora.x86_64")->property("count").toInt(), before);
        QCOMPARE(shownIn("profileOf:aurora.x86_64"), QStringLiteral("cinematic"));
    }

    void aProfileIsMadeRenamedAndDeleted()
    {
        clickAction("openProfiles");
        QTRY_VERIFY(find("duplicate:cinematic"));
        clickAction("newProfile");
        QTRY_VERIFY(named("nameField")->hasActiveFocus());
        type("evening");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(find("rename:evening") && std::filesystem::exists(library.config / "profiles/evening.conf"));
        QTRY_VERIFY(!find("nameField"));

        click(named("rename:evening"));
        QTRY_VERIFY(named("nameField")->hasActiveFocus());
        type("night");
        clickAction("useName");
        QTRY_VERIFY(find("rename:night") && !find("rename:evening") && std::filesystem::exists(library.config / "profiles/night.conf"));
        QTRY_VERIFY(!find("nameField"));

        click(named("delete:night"));
        QTRY_VERIFY(buttonOf("deleteForGood"));
        clickAction("deleteForGood");
        QTRY_VERIFY(!find("delete:night") && !std::filesystem::exists(library.config / "profiles/night.conf"));
        QTRY_VERIFY(!buttonOf("deleteForGood"));
    }

    void escapeLeavesADialogWithoutDoingIt()
    {
        click(named("duplicate:cinematic"));
        QTRY_VERIFY(named("nameField")->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!find("nameField"));
        QVERIFY(!std::filesystem::exists(library.config / "profiles/cinematic copy.conf"));
        QVERIFY(!named("delete:default")->isEnabled());
    }

    void aProfileIsExportedAndImported()
    {
        const std::filesystem::path file = library.home / "Documents/cinematic.vkdaedalus-profile";
        click(named("export:cinematic"));
        click(saying("Save"));
        QTRY_VERIFY(std::filesystem::exists(file) && read(file).find("Bloom = Bloom.fx") != std::string::npos);
        backFrom("exportDialog");

        clickAction("importProfile");
        QTRY_VERIFY(listed("cinematic.vkdaedalus-profile"));
        click(listed("cinematic.vkdaedalus-profile"));
        click(saying("Open"));
        backFrom("importDialog");
        QTRY_VERIFY(named("nameField")->hasActiveFocus());
        QCOMPARE(named("nameField")->property("text").toString(), QStringLiteral("cinematic 2"));
        type("from a friend");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(find("rename:from a friend") && read(library.config / "profiles/from a friend.conf").find("Bloom") != std::string::npos);
        QTRY_VERIFY(!find("nameField"));
    }

    void theLookIsChosenAndKept()
    {
        clickAction("openSettings");
        QTRY_VERIFY(find("colours"));
        QCOMPARE(kept("accent"), QString());
        const int purple = QColor(0x9b, 0x59, 0xb6).hue();
        QVERIFY(std::abs(accentHue() - purple) < 4);

        click(named("accentScheme"));
        QTRY_COMPARE(kept("accent"), QStringLiteral("scheme"));
        QTRY_VERIFY(std::abs(accentHue() - purple) > 20);
        click(named("accentOwn"));
        QTRY_VERIFY(isOpen("colourDialog"));
        QVERIFY(window->findChild<QObject*>(QStringLiteral("colourDialog"))->setProperty("selectedColor", QColor(0x2e, 0xcc, 0x71)));
        click(saying("OK"));
        backFrom("colourDialog");
        QTRY_COMPARE(kept("accent"), QStringLiteral("#2ecc71"));
        QTRY_VERIFY(std::abs(accentHue() - QColor(0x2e, 0xcc, 0x71).hue()) < 4);
        click(named("accentPurple"));
        QTRY_VERIFY(std::abs(accentHue() - purple) < 4);

        for (const auto& [scheme, dark] : {std::pair("BreezeDark", true), std::pair("BreezeLight", false)})
        {
            QVERIFY(tabTo(named("colours")));
            for (int presses = 0; presses < 40 && kept("colours") != QLatin1String(scheme); ++presses)
                QTest::keyClick(window, Qt::Key_Down);
            QTRY_COMPARE(kept("colours"), QLatin1String(scheme));
            QTRY_VERIFY((lightness() < 128) == dark);
        }

        QVERIFY(!find("Open Again") && !named("controls")->property("currentValue").toString().isEmpty());
        QVERIFY(tabTo(named("controls")));
        QTest::keyClick(window, Qt::Key_End);
        QTRY_COMPARE(kept("controls"), QStringLiteral("plain"));
        QTRY_VERIFY(saying("Open Again"));
    }

    void theOverlayIsSetForGames()
    {
        QTRY_VERIFY(find("overlayKey"));
        QVERIFY(tabTo(named("overlayKey")));
        QTest::keyClick(window, Qt::Key_End);
        QTRY_VERIFY(overlaySettings().contains("overlayKey = F12\n"));

        QVERIFY(tabTo(named("overlayColours")));
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_VERIFY(overlaySettings().contains("palette = desktop\n"));

        click(named("overlayAccentOwn"));
        QTRY_VERIFY(isOpen("overlayColourDialog"));
        QVERIFY(window->findChild<QObject*>(QStringLiteral("overlayColourDialog"))->setProperty("selectedColor", QColor(0x2e, 0xcc, 0x71)));
        click(saying("OK"));
        backFrom("overlayColourDialog");
        QTRY_VERIFY(overlaySettings().contains("accent = 2ecc71\n"));
        click(named("overlayAccentScheme"));
        QTRY_VERIFY(!overlaySettings().contains("accent"));

        QVERIFY(tabTo(named("overlayHud")));
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_VERIFY(overlaySettings().contains("hud = true\nhudItems = fps\n"));
        QVERIFY(tabTo(named("overlayNotice")));
        QTest::keyClick(window, Qt::Key_End);
        QTRY_VERIFY(overlaySettings().contains("launchNotice = never\n"));

        write(library.config / "settings.conf", "overlayKey = F1\n");
        std::filesystem::last_write_time(library.config / "settings.conf", std::filesystem::file_time_type::clock::now() + std::chrono::seconds(5));
        QTest::keyClick(window, Qt::Key_F5);
        QTRY_COMPARE(shownIn("overlayKey"), QStringLiteral("F1"));
        const int offered = named("overlayKey")->property("count").toInt();
        write(library.config / "settings.conf", "overlayKey = F1\nreloadKey = F8\n");
        std::filesystem::last_write_time(library.config / "settings.conf", std::filesystem::file_time_type::clock::now() + std::chrono::seconds(10));
        QTest::keyClick(window, Qt::Key_F5);
        QTRY_COMPARE(named("overlayKey")->property("count").toInt(), offered + 1);
        QCOMPARE(shownIn("overlayKey"), QStringLiteral("F1"));
    }

    void theKeyboardClosesTheWindow()
    {
        QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier);
        QTRY_VERIFY(!window->isVisible());
        window = nullptr;
    }

private:
    QQuickItem* find(const QString& name) const
    {
        return firstShown([&](const QQuickItem* item) { return item->objectName() == name; });
    }

    QQuickItem* named(const char* name) const
    {
        QQuickItem* item = nullptr;
        if (!QTest::qWaitFor([&] { return (item = find(QLatin1String(name))) != nullptr; }))
            qFatal("nothing in the window is named %s", name);
        return item;
    }

    QString shownIn(const char* picker) const
    {
        return named(picker)->property("displayText").toString();
    }

    QQuickItem* saying(const char* text) const
    {
        QQuickItem* item = nullptr;
        QStringList others;
        const auto  says = [&](const QQuickItem* candidate) {
            const QString said = candidate->property("text").toString().remove(QLatin1Char('&'));
            if (candidate->property("down").isValid() && !said.isEmpty())
                others.append(said);
            return candidate->property("down").isValid() && said == QLatin1String(text);
        };
        if (!QTest::qWaitFor([&] {
                others.clear();
                return (item = firstShown(says)) != nullptr;
            }))
            qFatal("no button in the window says %s, only: %s", text, qPrintable(others.join(QStringLiteral(", "))));
        return item;
    }

    QQuickItem* listed(const char* file) const
    {
        return firstShown([&](const QQuickItem* item) { return item->property("fileName").toString() == QLatin1String(file); });
    }

    QQuickItem* buttonOf(const char* action) const
    {
        const auto shows = [&](const QQuickItem* candidate) {
            const auto runs = [&](const char* property) {
                const QObject* of = candidate->property(property).value<QObject*>();
                return of && of->objectName() == QLatin1String(action);
            };
            return runs("action") || runs("tAction");
        };
        return firstShown(shows);
    }

    void clickAction(const char* action)
    {
        QQuickItem* button = nullptr;
        if (!QTest::qWaitFor([&] { return (button = buttonOf(action)) != nullptr && button->isEnabled(); }))
            qFatal("no button that can be clicked runs %s", action);
        click(button);
    }

    void click(QQuickItem* item)
    {
        const auto middle = [&] { return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint(); };
        QPoint     last;
        const bool stands = QTest::qWaitFor([&] {
            QTest::qWait(60);
            const QPoint now     = middle();
            const bool   settled = now == last && item->window()->contentItem()->contains(now);
            last                 = now;
            return settled;
        });
        if (!stands)
            qFatal("%s never comes to rest inside the window", qPrintable(item->objectName()));
        QTest::mouseClick(item->window(), Qt::LeftButton, {}, middle());
    }

    void type(const char* text)
    {
        for (const char* letter = text; *letter; ++letter)
            QTest::keyClick(window, *letter);
    }

    bool tabTo(const QQuickItem* item)
    {
        for (int presses = 0; presses < 60 && !item->hasActiveFocus(); ++presses)
            QTest::keyClick(window, Qt::Key_Tab);
        return item->hasActiveFocus();
    }

    void backFrom(const char* dialog)
    {
        QTRY_VERIFY(!isOpen(dialog));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
    }

    bool isOpen(const char* dialog) const
    {
        return window->findChild<QObject*>(QLatin1String(dialog))->property("visible").toBool();
    }

    QByteArray launchOptions() const
    {
        return QByteArray::fromStdString(read(library.localConfig));
    }

    QByteArray overlaySettings() const
    {
        return QByteArray::fromStdString(read(library.config / "settings.conf"));
    }

    QByteArray activeProfiles() const
    {
        return QByteArray::fromStdString(read(library.config / "configs/.active_profiles"));
    }

    QString kept(const char* key) const
    {
        return QSettings(QString::fromStdString((library.config / "application.conf").string()), QSettings::IniFormat).value(QLatin1String(key)).toString();
    }

    int lightness() const
    {
        return window->property("color").value<QColor>().lightness();
    }

    int accentHue() const
    {
        return named("colours")->property("palette").value<QPalette>().color(QPalette::Accent).hue();
    }

    const MadeUpLibrary&     library;
    MadeUpDesktop&           desktop;
    QString                  pictures;
    std::optional<AppWindow> app;
    QPointer<QQuickWindow>   window;
};

int main(int argc, char** argv)
{
    if (argc != 3 && argc != 4)
    {
        std::printf("usage: app-window-test <work folder> <desktop> [<folder for pictures>]\n");
        return 2;
    }
    const MadeUpLibrary library(std::filesystem::absolute(argv[1]));
    setenv("XDG_CURRENT_DESKTOP", argv[2], 1);
    std::filesystem::create_directories(library.home / "Documents");
    std::filesystem::create_directories(library.work / "run");
    std::filesystem::permissions(library.work / "run", std::filesystem::perms::owner_all);
    setenv("XDG_RUNTIME_DIR", (library.work / "run").c_str(), 1);
    setenv("LC_ALL", "C.UTF-8", 1);
    unsetenv("QT_QPA_PLATFORMTHEME");
    setenv("QT_QPA_PLATFORM", "offscreen", 1);
    setenv("QT_QUICK_BACKEND", "software", 1);
    qInstallMessageHandler(keepMessage);
    KIconTheme::initTheme();
    QApplication application(argc, argv);
    MadeUpDesktop desktop(QString::fromStdString(library.work.string()));
    if (desktop.hasABus())
    {
        desktop.has(QStringLiteral("color-scheme"), 1U);
        desktop.open();
    }
    WindowTest test(library, desktop, argc == 4 ? QString::fromLocal8Bit(argv[3]) : QString());
    return QTest::qExec(&test, QStringList{QStringLiteral("app-window-test"), QStringLiteral("-maxwarnings"), QStringLiteral("0")});
}

#include "window_test.moc"
