import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ScrollablePage {
    id: page

    title: "Games"

    readonly property var windowNames: ({"wayland": "Wayland", "xwayland": "XWayland", "x11": "X11"})
    readonly property var profileChoices: profiles.names.map(name => ({"text": name, "value": name})).concat([{"text": "None", "value": "none"}])

    function counted(number, one, many) {
        return number + " " + (number === 1 ? one : many);
    }

    actions: [
        Kirigami.Action {
            objectName: "switchAllOn"
            text: "Switch All On"
            icon.name: "edit-select-all-symbolic"
            enabled: games.canSwitchOn > 0
            onTriggered: games.switchEvery(true)
        },
        Kirigami.Action {
            objectName: "switchAllOff"
            text: "Switch All Off"
            icon.name: "edit-select-none-symbolic"
            enabled: games.canSwitchOff > 0
            onTriggered: games.switchEvery(false)
        }
    ]

    Connections {
        target: games
        function onEverySwitched(keys, on) {
            page.Controls.ApplicationWindow.window.showPassiveNotification(page.counted(keys.length, "game", "games") + " switched " + (on ? "on" : "off"), "long", "Undo", () => games.switchGames(keys, !on));
        }
    }

    Timer {
        interval: 2000
        repeat: true
        running: page.visible && games.runningLaunchers.length > 0 && Qt.application.active
        onTriggered: games.list()
    }

    header: ColumnLayout {
        spacing: 0
        Kirigami.InlineMessage {
            Layout.fillWidth: true
            position: Kirigami.InlineMessage.Position.Header
            type: Kirigami.MessageType.Error
            visible: games.problem !== ""
            text: games.problem
            showCloseButton: true
            onVisibleChanged: if (!visible) games.forgetProblem()
        }
        Kirigami.InlineMessage {
            Layout.fillWidth: true
            position: Kirigami.InlineMessage.Position.Header
            type: Kirigami.MessageType.Warning
            visible: !games.runCommandFound
            text: "vkdaedalus-run is in none of the folders of PATH, so no game can be switched on."
        }
        Kirigami.InlineMessage {
            Layout.fillWidth: true
            position: Kirigami.InlineMessage.Position.Header
            type: Kirigami.MessageType.Information
            visible: games.runCommandFound && games.gamesFound && !games.everOn
            text: "Switch a game on and start it from its launcher. In the game, " + overlayKey + " opens the overlay."
        }
        Repeater {
            model: games.runningLaunchers
            Kirigami.InlineMessage {
                required property string modelData
                Layout.fillWidth: true
                position: Kirigami.InlineMessage.Position.Header
                type: Kirigami.MessageType.Information
                visible: true
                text: modelData + " is running. Close it to switch its games: it would write its own launch options back."
                actions: [
                    Kirigami.Action {
                        visible: games.canClose(modelData)
                        text: "Close " + modelData
                        icon.name: "window-close-symbolic"
                        onTriggered: games.close(modelData)
                    }
                ]
            }
        }
        Repeater {
            model: games.notes
            Kirigami.InlineMessage {
                required property string modelData
                Layout.fillWidth: true
                position: Kirigami.InlineMessage.Position.Header
                type: Kirigami.MessageType.Information
                visible: true
                text: modelData
            }
        }
        Kirigami.SearchField {
            objectName: "searchField"
            Layout.fillWidth: true
            Layout.margins: Kirigami.Units.smallSpacing
            visible: games.gamesFound || games.search !== ""
            onTextChanged: games.search = text
        }
    }

    component ProgramLine: RowLayout {
        id: line

        required property string program
        required property string window
        required property string profile
        required property bool leftOut
        property bool named: true

        signal focused()

        spacing: Kirigami.Units.largeSpacing

        Controls.Label {
            Layout.fillWidth: true
            visible: line.named
            text: line.program
            elide: Text.ElideMiddle
            color: Kirigami.Theme.disabledTextColor
        }
        Controls.Label {
            visible: text !== ""
            text: line.leftOut ? "Left out" : page.windowNames[line.window] ?? ""
            color: Kirigami.Theme.disabledTextColor
            Accessible.name: line.leftOut ? line.program + " is left out until a profile is picked" : "Window system of " + line.program + ": " + text
        }
        Controls.ComboBox {
            readonly property int chosen: page.profileChoices.findIndex(choice => choice.value === line.profile)

            objectName: "profileOf:" + line.program
            model: page.profileChoices
            textRole: "text"
            valueRole: "value"
            currentIndex: chosen
            onActivated: {
                games.runProfile(line.program, currentValue);
                currentIndex = Qt.binding(() => chosen);
            }
            onActiveFocusChanged: if (activeFocus)
                line.focused()
            Accessible.name: "Profile of " + line.program
        }
    }

    ListView {
        id: list

        model: games
        currentIndex: -1

        section.property: "launcher"
        section.delegate: Kirigami.ListSectionHeader {
            required property string section
            width: ListView.view.width
            text: section === "" ? "Other Programs" : section
        }

        delegate: Controls.ItemDelegate {
            id: row

            required property int index
            required property string key
            required property string name
            required property bool on
            required property bool launcherRuns
            required property bool isGame
            required property var programs
            readonly property bool changeable: isGame && !launcherRuns && (on || games.runCommandFound)

            function show() {
                list.positionViewAtIndex(index, ListView.Contain);
            }

            width: ListView.view.width
            hoverEnabled: changeable
            onClicked: if (changeable)
                games.switchGames([key], !on)

            contentItem: ColumnLayout {
                spacing: Kirigami.Units.smallSpacing
                RowLayout {
                    spacing: Kirigami.Units.largeSpacing
                    RowText {
                        Layout.fillWidth: true
                        title: row.name
                        subtitle: row.isGame && row.on && row.programs.length === 0 ? "Not started with vkDaedalus yet" : ""
                    }
                    Loader {
                        active: !row.isGame
                        visible: active
                        sourceComponent: ProgramLine {
                            named: false
                            program: row.programs[0].name
                            window: row.programs[0].window
                            profile: row.programs[0].profile
                            leftOut: row.programs[0].leftOut
                            onFocused: row.show()
                        }
                    }
                    Controls.Switch {
                        objectName: "switchOf:" + row.key
                        visible: row.isGame
                        enabled: row.changeable
                        checked: row.on
                        onToggled: {
                            games.switchGames([row.key], checked);
                            checked = Qt.binding(() => row.on);
                        }
                        onActiveFocusChanged: if (activeFocus)
                            row.show()
                        Accessible.name: row.name
                    }
                }
                Repeater {
                    model: row.isGame ? row.programs : []
                    ProgramLine {
                        required property var modelData
                        Layout.fillWidth: true
                        program: modelData.name
                        window: modelData.window
                        profile: modelData.profile
                        leftOut: modelData.leftOut
                        onFocused: row.show()
                    }
                }
            }
        }

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - Kirigami.Units.gridUnit * 4
            visible: list.count === 0
            icon.name: games.search === "" ? "applications-games-symbolic" : "edit-find-symbolic"
            text: games.search === "" ? "No games found" : "No game matches"
            explanation: games.search === "" ? "vkDaedalus lists the installed games of Steam, Lutris, Heroic and Faugus Launcher and every program that ran with it." : ""
        }
    }
}
