import QtQuick
import io.github.daaboulex.vkdaedalus.style
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

T.Switch {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, implicitContentWidth + leftPadding + rightPadding, implicitIndicatorWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, implicitContentHeight + topPadding + bottomPadding, implicitIndicatorHeight + topPadding + bottomPadding)
    spacing: Sheet.spacing

    indicator: Rectangle {
        implicitWidth: 46
        implicitHeight: 26
        x: control.text ? (control.mirrored ? control.width - width - control.rightPadding : control.leftPadding) : control.leftPadding + (control.availableWidth - width) / 2
        y: control.topPadding + (control.availableHeight - height) / 2
        radius: Sheet.radius > 0 ? height / 2 : 0
        color: control.checked ? Kirigami.Theme.highlightColor : Qt.alpha(Kirigami.Theme.textColor, control.down ? 0.3 : control.hovered ? 0.25 : 0.2)
        border.width: Sheet.highContrast ? 1 : 0
        border.color: Qt.alpha(Kirigami.Theme.textColor, Sheet.strongEdge)
        opacity: control.enabled ? 1 : 0.5

        Ring {
            control: control
            radius: parent.radius
        }

        Rectangle {
            x: 3 + (control.mirrored ? 1 - control.visualPosition : control.visualPosition) * (parent.width - width - 6)
            anchors.verticalCenter: parent.verticalCenter
            width: 20
            height: 20
            radius: Sheet.radius > 0 ? 10 : 0
            color: "white"
            border.width: 1
            border.color: Qt.rgba(0, 0, 0, 0.15)
        }
    }

    contentItem: Text {
        leftPadding: control.text && !control.mirrored ? control.indicator.width + control.spacing : 0
        rightPadding: control.text && control.mirrored ? control.indicator.width + control.spacing : 0
        text: control.text
        font: control.font
        color: Kirigami.Theme.textColor
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
        opacity: control.enabled ? 1 : 0.5
    }
}
