import QtQuick
import io.github.daaboulex.vkdaedalus.style
import org.kde.kirigami as Kirigami

Rectangle {
    id: field

    required property Item control

    readonly property color ink: control.Kirigami.Theme.textColor

    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.inherit: false

    implicitWidth: Sheet.height * 4
    implicitHeight: Sheet.height
    radius: Sheet.radius
    color: Sheet.outline ? Kirigami.Theme.backgroundColor : Qt.alpha(ink, 0.1)
    border.width: control.activeFocus ? 2 : Sheet.outline || Sheet.highContrast ? 1 : 0
    border.color: control.activeFocus ? control.Kirigami.Theme.focusColor : Qt.alpha(ink, Sheet.highContrast ? Sheet.strongEdge : 0.22)
}
