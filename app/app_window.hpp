#ifndef APP_WINDOW_HPP_INCLUDED
#define APP_WINDOW_HPP_INCLUDED

#include "appearance.hpp"
#include "control_style.hpp"
#include "desktop_portal.hpp"
#include "games_model.hpp"
#include "overlay_settings.hpp"
#include "profiles_model.hpp"

#include <QQmlApplicationEngine>
#include <QString>

class QQuickWindow;

class AppWindow
{
public:
    AppWindow(const QString& firstPage, const vkBasalt::GamesEnvironment& environment);

    QQuickWindow* window() const;

private:
    QString               desktop;
    ControlStyles         styles;
    Appearance            appearance;
    const DesktopSheet*   shown;
    Sheet                 sheet;
    DesktopPortal         portal;
    GamesModel            games;
    ProfilesModel         profiles;
    OverlaySettings       gameOverlay;
    QQmlApplicationEngine engine;
};

#endif
