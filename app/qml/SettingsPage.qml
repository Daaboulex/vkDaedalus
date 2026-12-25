import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs as Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ScrollablePage {
    id: page

    title: "Settings"

    Kirigami.FormLayout {
        Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: "Appearance"
        }
        ColumnLayout {
            Kirigami.FormData.label: "Accent colour:"
            Kirigami.FormData.buddyFor: own
            spacing: Kirigami.Units.smallSpacing
            Controls.RadioButton {
                id: own
                text: "Breeze purple"
                checked: appearance.accent === "breeze-purple"
                onToggled: appearance.accent = "breeze-purple"
            }
            Controls.RadioButton {
                text: "The desktop's"
                checked: appearance.accent === "desktop"
                onToggled: appearance.accent = "desktop"
            }
            RowLayout {
                spacing: Kirigami.Units.smallSpacing
                Controls.RadioButton {
                    id: custom
                    text: "My own"
                    checked: appearance.accent !== "breeze-purple" && appearance.accent !== "desktop"
                    onToggled: colourDialog.open()
                }
                Controls.Button {
                    visible: custom.checked
                    text: "Change"
                    icon.name: "color-picker-symbolic"
                    onClicked: colourDialog.open()
                }
            }
        }
    }

    Dialogs.ColorDialog {
        id: colourDialog
        title: "Accent colour"
        selectedColor: appearance.customAccent.valid ? appearance.customAccent : appearance.ownAccent
        onAccepted: appearance.accent = selectedColor.toString()
        onRejected: custom.checked = Qt.binding(() => appearance.accent !== "breeze-purple" && appearance.accent !== "desktop")
    }
}
