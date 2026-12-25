import QtQuick
import io.github.daaboulex.vkdaedalus.style
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

T.ToolSeparator {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, implicitContentHeight + topPadding + bottomPadding)
    padding: Sheet.spacing

    contentItem: Rectangle {
        implicitWidth: control.vertical ? 1 : Sheet.height - 2 * Sheet.spacing
        implicitHeight: control.vertical ? Sheet.height - 2 * Sheet.spacing : 1
        color: Qt.alpha(Kirigami.Theme.textColor, Sheet.highContrast ? Sheet.strongEdge : 0.2)
    }
}
