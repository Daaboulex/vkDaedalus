import QtQuick
import io.github.daaboulex.vkdaedalus.style
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

T.MenuSeparator {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, implicitContentHeight + topPadding + bottomPadding)
    verticalPadding: Math.round(Sheet.spacing / 2)

    contentItem: Rectangle {
        implicitWidth: Sheet.height * 4
        implicitHeight: 1
        color: Qt.alpha(Kirigami.Theme.textColor, Sheet.highContrast ? Sheet.strongEdge : 0.15)
    }
}
