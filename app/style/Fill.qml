import QtQuick
import io.github.daaboulex.vkdaedalus.style
import org.kde.kirigami as Kirigami

Rectangle {
    id: fill

    required property Item control
    property bool flat: false
    property bool lit: false
    property bool sunk: false
    property bool accented: false

    readonly property color ink: Kirigami.Theme.textColor
    readonly property var steps: Sheet.outline ? [0, 0.04, 0.09, 0.18] : [0, 0.1, 0.15, 0.3]
    readonly property int rest: flat && !lit ? 0 : 1
    readonly property int step: !control.enabled ? rest : sunk ? 3 : control.hovered ? 2 : rest

    implicitWidth: Sheet.height
    implicitHeight: Sheet.height
    radius: Sheet.radius
    color: accented ? Qt.tint(Kirigami.Theme.highlightColor, Qt.alpha(ink, steps[step] / 2)) : Qt.alpha(ink, steps[step])
    border.width: accented ? 0 : Sheet.highContrast ? (!flat || step > 0 ? 1 : 0) : Sheet.outline && !flat ? 1 : 0
    border.color: Qt.alpha(ink, Sheet.highContrast ? Sheet.strongEdge : 0.22)

    Ring {
        control: fill.control
        radius: fill.radius
    }
}
