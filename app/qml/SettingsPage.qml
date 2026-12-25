import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs as Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ScrollablePage {
    id: page

    title: "Settings"

    readonly property bool ownColour: appearance.accent !== "breeze-purple" && appearance.accent !== "scheme"

    component Choice: Controls.ComboBox {
        id: choice

        required property string chosen
        required property var choices
        readonly property int chosenIndex: choices.findIndex(offered => offered.value === chosen)

        signal picked(string value)

        model: choices
        textRole: "text"
        valueRole: "value"
        currentIndex: chosenIndex
        onActivated: {
            picked(currentValue);
            currentIndex = Qt.binding(() => chosenIndex);
        }
    }

    Kirigami.FormLayout {
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: "Appearance"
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
