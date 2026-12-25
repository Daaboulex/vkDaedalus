import QtQuick
import io.github.daaboulex.vkdaedalus.style
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

T.ToolTip {
    id: control

    x: parent ? (parent.width - implicitWidth) / 2 : 0
    y: -implicitHeight - Sheet.spacing
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, contentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, contentHeight + topPadding + bottomPadding)
    contentWidth: Math.min(words.implicitWidth, Kirigami.Units.gridUnit * 22)
    margins: Sheet.spacing
    horizontalPadding: Sheet.padding
    verticalPadding: Sheet.spacing
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent | T.Popup.CloseOnReleaseOutsideParent

    Kirigami.Theme.colorSet: Kirigami.Theme.Tooltip
    Kirigami.Theme.inherit: false

    contentItem: Text {
        id: words

        text: control.text
        font: control.font
        wrapMode: Text.Wrap
        color: Kirigami.Theme.textColor
    }

    background: Rectangle {
        radius: Sheet.radius
        color: Kirigami.Theme.backgroundColor
        border.width: 1
        border.color: Qt.alpha(Kirigami.Theme.textColor, Sheet.highContrast ? Sheet.strongEdge : 0.18)
    }
}
