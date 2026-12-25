import QtQuick
import org.kde.kirigami as Kirigami

Rectangle {
    id: ring

    required property Item control

    anchors.fill: parent
    color: "transparent"
    border.width: 2
    border.color: Kirigami.Theme.focusColor
    visible: control.visualFocus || (control.activeFocus && control.focusReason === Qt.PopupFocusReason)
}
