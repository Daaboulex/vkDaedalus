import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs as Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ScrollablePage {
    id: page

    title: "Settings"

    readonly property bool ownColour: appearance.accent !== "breeze-purple" && appearance.accent !== "scheme"

    component Section: Kirigami.Separator {
        required property string title
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: title
    }

    header: Kirigami.InlineMessage {
        position: Kirigami.InlineMessage.Position.Header
        type: Kirigami.MessageType.Error
        visible: gameOverlay.problem !== ""
        text: gameOverlay.problem
    }

    Kirigami.FormLayout {
        Section {
            title: "Overlay in games"
        }
        Choice {
            objectName: "overlayKey"
            Kirigami.FormData.label: "Opens with:"
            choices: gameOverlay.keyChoices
            chosen: gameOverlay.key
            onPicked: value => gameOverlay.key = value
        }
        Choice {
            objectName: "overlayColours"
            Kirigami.FormData.label: "Colours:"
            choices: gameOverlay.colourChoices
            chosen: gameOverlay.colours
            onPicked: value => gameOverlay.colours = value
        }
        ColumnLayout {
            Kirigami.FormData.label: "Accent:"
            Kirigami.FormData.buddyFor: overlaySchemeAccent
            spacing: Kirigami.Units.smallSpacing
            Controls.RadioButton {
                id: overlaySchemeAccent
                objectName: "overlayAccentScheme"
                text: "The one that comes with the colours"
                checked: !gameOverlay.ownAccent
                onToggled: gameOverlay.useSchemeAccent()
            }
            RowLayout {
                spacing: Kirigami.Units.smallSpacing
                Controls.RadioButton {
                    id: overlayOwnAccent
                    objectName: "overlayAccentOwn"
                    text: "My own"
                    checked: gameOverlay.ownAccent
                    onToggled: overlayColourDialog.open()
                }
                Controls.Button {
                    visible: overlayOwnAccent.checked
                    text: "Choose…"
                    icon.name: "color-picker-symbolic"
                    onClicked: overlayColourDialog.open()
                }
            }
        }
        Choice {
            objectName: "overlayHud"
            Kirigami.FormData.label: "HUD:"
            choices: gameOverlay.hudChoices
            chosen: gameOverlay.hud
            onPicked: value => gameOverlay.hud = value
        }
        Choice {
            objectName: "overlayNotice"
            Kirigami.FormData.label: "Launch notice:"
            choices: gameOverlay.noticeChoices
            chosen: gameOverlay.notice
            onPicked: value => gameOverlay.notice = value
        }

        Section {
            title: "This window"
        }
        Choice {
            objectName: "colours"
            Kirigami.FormData.label: "Colours:"
            choices: appearance.colourChoices
            chosen: appearance.colours
            onPicked: value => appearance.colours = value
        }
        ColumnLayout {
            Kirigami.FormData.label: "Accent:"
            Kirigami.FormData.buddyFor: purple
            spacing: Kirigami.Units.smallSpacing
            Controls.RadioButton {
                id: purple
                objectName: "accentPurple"
                text: "Breeze purple"
                checked: appearance.accent === "breeze-purple"
                onToggled: appearance.accent = "breeze-purple"
            }
            Controls.RadioButton {
                objectName: "accentScheme"
                text: "The one that comes with the colours"
                checked: appearance.accent === "scheme"
                onToggled: appearance.accent = "scheme"
            }
            RowLayout {
                spacing: Kirigami.Units.smallSpacing
                Controls.RadioButton {
                    id: own
                    objectName: "accentOwn"
                    text: "My own"
                    checked: page.ownColour
                    onToggled: colourDialog.open()
                }
                Controls.Button {
                    visible: own.checked
                    text: "Choose…"
                    icon.name: "color-picker-symbolic"
                    onClicked: colourDialog.open()
                }
            }
        }
        Choice {
            objectName: "controls"
            Kirigami.FormData.label: "Buttons and lists:"
            choices: [
                {"text": "Follow the desktop", "value": "desktop"},
                {"text": "Plasma", "value": "plasma"},
                {"text": "GNOME", "value": "gnome"},
                {"text": "Plain", "value": "plain"}
            ]
            chosen: appearance.controls
            onPicked: value => appearance.controls = value
        }
        RowLayout {
            visible: appearance.controlsWait
            spacing: Kirigami.Units.smallSpacing
            Controls.Label {
                text: "Shown when vkDaedalus opens again."
            }
            Controls.Button {
                text: "Open Again"
                icon.name: "view-refresh-symbolic"
                onClicked: appearance.openAgain()
            }
        }
    }

    Dialogs.ColorDialog {
        id: overlayColourDialog
        objectName: "overlayColourDialog"
        title: "Overlay accent"
        selectedColor: gameOverlay.ownAccent ? gameOverlay.accent : appearance.shownAccent
        onAccepted: gameOverlay.accent = selectedColor
        onRejected: {
            overlaySchemeAccent.checked = Qt.binding(() => !gameOverlay.ownAccent);
            overlayOwnAccent.checked = Qt.binding(() => gameOverlay.ownAccent);
        }
    }
    Dialogs.ColorDialog {
        id: colourDialog
        objectName: "colourDialog"
        title: "Accent"
        selectedColor: appearance.shownAccent
        onAccepted: appearance.accent = selectedColor.toString()
        onRejected: {
            purple.checked = Qt.binding(() => appearance.accent === "breeze-purple");
            own.checked = Qt.binding(() => page.ownColour);
        }
    }
}
