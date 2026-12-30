#include "../desktop_portal.hpp"
#include "made_up_desktop.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QTest>

#include <cstdio>

namespace
{
    constexpr int skippedByMeson = 77;

    int failures = 0;

    void expect(bool ok, const char* what)
    {
        if (!ok)
        {
            std::printf("FAIL %s\n", what);
            failures++;
        }
    }
}

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::printf("usage: desktop-portal-test <work folder>\n");
        return 2;
    }
    QCoreApplication application(argc, argv);
    QDir().mkpath(QString::fromLocal8Bit(argv[1]));
    MadeUpDesktop desktop(QString::fromLocal8Bit(argv[1]));
    if (!desktop.hasABus())
    {
        std::printf("skipped: there is no dbus-daemon in PATH\n");
        return skippedByMeson;
    }
    const QString scheme   = QStringLiteral("color-scheme");
    const QString accent   = QStringLiteral("accent-color");
    const QString contrast = QStringLiteral("contrast");

    const DesktopPortal none;
    expect(!none.wishes().dark && !none.wishes().accent && !none.wishes().highContrast, "without a portal the desktop wishes nothing");

    desktop.has(scheme, 1U);
    desktop.has(accent, QVariant::fromValue(ShareOfEach{0.2, 0.4, 0.6}));
    desktop.has(contrast, 1U);
    desktop.open();
    DesktopPortal portal;
    expect(portal.wishes().dark == true && portal.wishes().accent == QColor::fromRgbF(0.2F, 0.4F, 0.6F) && portal.wishes().highContrast,
           "dark, the accent and high contrast are read at the start");

    int changes = 0;
    QObject::connect(&portal, &DesktopPortal::changed, &application, [&changes] { changes++; });
    desktop.changesTo(scheme, 2U);
    expect(QTest::qWaitFor([&] { return portal.wishes().dark == false; }) && changes == 1, "a change to light arrives while it runs");
    desktop.changesTo(scheme, 0U);
    expect(QTest::qWaitFor([&] { return !portal.wishes().dark; }), "no preference is neither dark nor light");
    desktop.changesTo(accent, QVariant::fromValue(ShareOfEach{-1, -1, -1}));
    expect(QTest::qWaitFor([&] { return !portal.wishes().accent; }), "a colour outside the range means no accent");
    desktop.changesTo(contrast, 0U);
    expect(QTest::qWaitFor([&] { return !portal.wishes().highContrast; }), "high contrast is switched off again");

    desktop.has(scheme, 1U);
    desktop.holdsItsAnswer = true;
    QElapsedTimer took;
    took.start();
    const DesktopPortal slow;
    expect(!slow.wishes().dark && took.elapsed() < 10'000, "a portal that takes long does not hold the window back");
    desktop.holdsItsAnswer = false;
    expect(QTest::qWaitFor([&] { return slow.wishes().dark == true; }), "and is followed once it answers");

    if (failures == 0)
        std::printf("desktop portal: all cases passed\n");
    return failures == 0 ? 0 : 1;
}
