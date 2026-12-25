import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ScrollablePage {
    id: page

    title: "Profiles"

    property string problem: ""

    function ask(heading, label, name, done) {
        nameSheet.heading = heading;
        nameSheet.label = label;
        nameSheet.done = done;
        nameField.text = name;
        nameSheet.open();
        nameField.selectAll();
        nameField.forceActiveFocus();
    }

    actions: [
        Kirigami.Action {
            text: "New profile"
            icon.name: "list-add-symbolic"
            onTriggered: page.ask("New profile", "Create", "", name => profiles.create(name, ""))
        },
        Kirigami.Action {
            text: "Import"
            icon.name: "document-import-symbolic"
            onTriggered: importDialog.open()
        }
    ]

    header: ColumnLayout {
        spacing: 0
        Kirigami.InlineMessage {
            Layout.fillWidth: true
            position: Kirigami.InlineMessage.Position.Header
            type: Kirigami.MessageType.Error
            visible: page.problem !== ""
            text: page.problem
            showCloseButton: true
            onVisibleChanged: if (!visible) page.problem = ""
        }
        Kirigami.InlineMessage {
            Layout.fillWidth: true
            position: Kirigami.InlineMessage.Position.Header
            type: Kirigami.MessageType.Positive
            visible: profiles.note !== ""
            text: profiles.note
            showCloseButton: true
            onVisibleChanged: if (!visible) profiles.forgetNote()
        }
    }

    FileDialog {
        id: exportDialog

        property string profile: ""

        title: "Export " + profile
        fileMode: FileDialog.SaveFile
        nameFilters: ["vkDaedalus profile (*.vkdaedalus-profile)"]
        defaultSuffix: "vkdaedalus-profile"
        onAccepted: page.problem = profiles.share(profile, selectedFile)
    }

    FileDialog {
        id: importDialog

        title: "Import a profile"
        fileMode: FileDialog.OpenFile
        nameFilters: ["vkDaedalus profile (*.vkdaedalus-profile)", "Every file (*)"]
        onAccepted: {
            const file = selectedFile;
            page.ask("Import a profile", "Import", profiles.nameIn(file), name => profiles.receive(file, name));
        }
    }

    ListView {
        model: profiles
        currentIndex: -1

        delegate: Controls.ItemDelegate {
            id: row

            required property string name
            required property var programs
            required property bool fixed

            width: ListView.view.width
            hoverEnabled: true
            down: false

            contentItem: RowLayout {
                spacing: Kirigami.Units.smallSpacing
                RowText {
                    Layout.fillWidth: true
                    title: row.name
                    subtitle: row.programs.length === 0 ? "No game runs it" : row.programs.join(", ")
                }
                Controls.ToolButton {
                    icon.name: "edit-copy-symbolic"
                    text: "Duplicate"
                    display: Controls.AbstractButton.IconOnly
                    Controls.ToolTip.text: text
                    Controls.ToolTip.visible: hovered
                    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
                    onClicked: page.ask("Duplicate " + row.name, "Duplicate", row.name + " copy", name => profiles.create(name, row.name))
                }
                Controls.ToolButton {
                    icon.name: "document-export-symbolic"
                    text: "Export"
                    display: Controls.AbstractButton.IconOnly
                    Controls.ToolTip.text: text
                    Controls.ToolTip.visible: hovered
                    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
                    onClicked: {
                        exportDialog.profile = row.name;
                        exportDialog.open();
                    }
                }
                Controls.ToolButton {
                    icon.name: "edit-rename-symbolic"
                    text: "Rename"
                    display: Controls.AbstractButton.IconOnly
                    enabled: !row.fixed
                    Controls.ToolTip.text: row.fixed ? "Every game starts on default, so it keeps its name" : text
                    Controls.ToolTip.visible: hovered
                    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
                    onClicked: page.ask("Rename " + row.name, "Rename", row.name, name => profiles.rename(row.name, name))
                }
                Controls.ToolButton {
                    icon.name: "edit-delete-symbolic"
                    text: "Delete"
                    display: Controls.AbstractButton.IconOnly
                    enabled: !row.fixed
                    Controls.ToolTip.text: row.fixed ? "Every game starts on default, so it stays" : text
                    Controls.ToolTip.visible: hovered
                    Controls.ToolTip.delay: Kirigami.Units.toolTipDelay
                    onClicked: {
                        deleteDialog.profile = row.name;
                        deleteDialog.programs = row.programs;
                        deleteDialog.open();
                    }
                }
            }
        }
    }

    Kirigami.PromptDialog {
        id: nameSheet

        property string heading: ""
        property string label: ""
        property var done: null
        readonly property string nameProblem: nameField.text === "" ? "" : profiles.nameProblem(nameField.text)

        title: heading
        standardButtons: Kirigami.Dialog.NoButton
        customFooterActions: [
            Kirigami.Action {
                text: nameSheet.label
                icon.name: "dialog-ok-symbolic"
                enabled: nameField.text !== "" && nameSheet.nameProblem === ""
                onTriggered: {
                    page.problem = nameSheet.done(nameField.text);
                    nameSheet.close();
                }
            },
            Kirigami.Action {
                text: "Cancel"
                icon.name: "dialog-cancel-symbolic"
                onTriggered: nameSheet.close()
            }
        ]

        ColumnLayout {
            spacing: Kirigami.Units.smallSpacing
            Controls.TextField {
                id: nameField
                Layout.fillWidth: true
                placeholderText: "Name"
                Accessible.name: placeholderText
                onAccepted: if (text !== "" && nameSheet.nameProblem === "") {
                    page.problem = nameSheet.done(text);
                    nameSheet.close();
                }
            }
            Controls.Label {
                Layout.fillWidth: true
                visible: nameSheet.nameProblem !== ""
                text: nameSheet.nameProblem
                color: Kirigami.Theme.negativeTextColor
                wrapMode: Text.Wrap
            }
        }
    }

    Kirigami.PromptDialog {
        id: deleteDialog

        property string profile: ""
        property var programs: []

        title: "Delete " + profile + "?"
        subtitle: programs.length === 0 ? "No game runs it." : programs.join(", ") + (programs.length === 1 ? " goes" : " go") + " back to default."
        standardButtons: Kirigami.Dialog.NoButton
        customFooterActions: [
            Kirigami.Action {
                text: "Delete"
                icon.name: "edit-delete-symbolic"
                onTriggered: {
                    page.problem = profiles.remove(deleteDialog.profile);
                    deleteDialog.close();
                }
            },
            Kirigami.Action {
                text: "Cancel"
                icon.name: "dialog-cancel-symbolic"
                onTriggered: deleteDialog.close()
            }
        ]
    }
}
