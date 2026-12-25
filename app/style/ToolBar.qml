import QtQuick
import io.github.daaboulex.vkdaedalus.style
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

T.ToolBar {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, contentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, contentHeight + topPadding + bottomPadding)
    padding: Sheet.spacing

    background: Rectangle {
        implicitHeight: Sheet.height + Sheet.spacing * 2
        color: Kirigami.Theme.backgroundColor

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            y: control.position === T.ToolBar.Header ? parent.height - 1 : 0
            height: 1
            color: Qt.alpha(Kirigami.Theme.textColor, Sheet.highContrast ? Sheet.strongEdge : 0.15)
        }
    }
}
