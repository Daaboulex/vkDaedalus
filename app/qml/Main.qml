import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
    id: root

    width: Kirigami.Units.gridUnit * 54
    height: Kirigami.Units.gridUnit * 36
    minimumWidth: Kirigami.Units.gridUnit * 20
    minimumHeight: Kirigami.Units.gridUnit * 20
    title: pageStack.currentItem ? pageStack.currentItem.title : ""

    property string page: firstPage

    onActiveChanged: if (active)
        readAgain()

    Shortcut {
        sequences: [StandardKey.Close, StandardKey.Quit]
        onActivated: root.close()
    }
    Shortcut {
        sequences: [StandardKey.Refresh]
        onActivated: root.readAgain()
    }

    function readAgain() {
        profiles.list();
        games.list();
        gameOverlay.readAgain();
    }

    function pageOf(name) {
        return name === "profiles" ? profilesPage : name === "settings" ? settingsPage : gamesPage;
    }

    function open(name) {
        page = name;
        pageStack.clear();
        pageStack.push(pageOf(name));
    }

    pageStack.initialPage: pageOf(firstPage)

    globalDrawer: Kirigami.GlobalDrawer {
        isMenu: false
        modal: !root.wideScreen
        collapsible: false
        width: Kirigami.Units.gridUnit * 11
        header: Kirigami.AbstractApplicationHeader {
            contentItem: Row {
                leftPadding: Kirigami.Units.largeSpacing
                spacing: Kirigami.Units.smallSpacing
                Kirigami.Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Kirigami.Units.iconSizes.smallMedium
                    height: width
                    source: "qrc:/icons/vkdaedalus-symbolic.svg"
                    isMask: true
                    color: Kirigami.Theme.highlightColor
                }
                Kirigami.Heading {
                    anchors.verticalCenter: parent.verticalCenter
                    level: 4
                    text: "vkDaedalus"
                }
            }
        }
        actions: [
            Kirigami.Action {
                objectName: "openGames"
                text: "Games"
                icon.name: "applications-games-symbolic"
                checked: root.page === "games"
                onTriggered: root.open("games")
            },
            Kirigami.Action {
                objectName: "openProfiles"
                text: "Profiles"
                icon.name: "view-list-details-symbolic"
                checked: root.page === "profiles"
                onTriggered: root.open("profiles")
            },
            Kirigami.Action {
                objectName: "openSettings"
                text: "Settings"
                icon.name: "configure-symbolic"
                checked: root.page === "settings"
                onTriggered: root.open("settings")
            }
        ]
    }

    GamesPage {
        id: gamesPage
        visible: false
    }
    ProfilesPage {
        id: profilesPage
        visible: false
    }
    SettingsPage {
        id: settingsPage
        visible: false
    }
}
