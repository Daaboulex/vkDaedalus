import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ScrollablePage {
    id: page

    title: "Games"

    actions: [
        Kirigami.Action {
            text: "Look again"
            icon.name: "view-refresh-symbolic"
            onTriggered: games.list()
        }
    ]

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
        Repeater {
            model: games.runningLaunchers
            Kirigami.InlineMessage {
                required property string modelData
                Layout.fillWidth: true
                position: Kirigami.InlineMessage.Position.Header
                type: Kirigami.MessageType.Information
                visible: true
                text: modelData + " is running. Close it to switch its games: while it runs it reads no change and writes its own launch options back."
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
    }

    readonly property var windowNames: ({"wayland": "Wayland", "xwayland": "XWayland", "x11": "X11"})
    readonly property var profileChoices: profiles.names.map(name => ({"text": name, "value": name})).concat([{"text": "None: vkDaedalus stays out", "value": "none"}])

    component ProgramLine: RowLayout {
        id: line

        required property string program
        required property string window
        required property string profile
        property bool named: true

        spacing: Kirigami.Units.largeSpacing

        Controls.Label {
            Layout.fillWidth: true
            visible: line.named
            text: line.program
            elide: Text.ElideMiddle
            color: Kirigami.Theme.disabledTextColor
        }
        Controls.Label {
            visible: line.window !== ""
            text: page.windowNames[line.window] ?? ""
            color: Kirigami.Theme.disabledTextColor
            Accessible.name: "Window system of " + line.program + ": " + text
        }
        Controls.ComboBox {
            model: page.profileChoices
            textRole: "text"
            valueRole: "value"
            Component.onCompleted: currentIndex = indexOfValue(line.profile)
            onActivated: games.runProfile(line.program, currentValue)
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
            text: section === "" ? "Other programs" : section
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

            width: ListView.view.width
            hoverEnabled: changeable
            onClicked: if (changeable) games.switchGame(index, !on)

            contentItem: ColumnLayout {
                spacing: Kirigami.Units.smallSpacing
                RowLayout {
                    spacing: Kirigami.Units.largeSpacing
                    RowText {
                        Layout.fillWidth: true
                        title: row.name
                        subtitle: row.isGame && row.on && row.programs.length === 0 ? "No run with vkDaedalus recorded yet" : ""
                    }
                    ProgramLine {
                        visible: !row.isGame
                        named: false
                        program: row.isGame ? "" : row.programs[0].name
                        window: row.isGame ? "" : row.programs[0].window
                        profile: row.isGame ? "" : row.programs[0].profile
                    }
                    Controls.Switch {
                        visible: row.isGame
                        enabled: row.changeable
                        checked: row.on
                        onToggled: games.switchGame(row.index, checked)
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
                    }
                }
            }
        }

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: parent.width - Kirigami.Units.gridUnit * 4
            visible: list.count === 0
            icon.name: "applications-games-symbolic"
            text: "No games found"
            explanation: "vkDaedalus lists the installed games of Steam, Lutris, Heroic and Faugus Launcher and every program that ran with it."
        }
    }
}
