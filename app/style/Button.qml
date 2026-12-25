import QtQuick
import io.github.daaboulex.vkdaedalus.style
import QtQuick.Controls.impl
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

T.Button {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, implicitContentHeight + topPadding + bottomPadding)
    horizontalPadding: display === T.AbstractButton.IconOnly ? 0 : Sheet.buttonPadding
    font.bold: Sheet.boldButtons
    spacing: Sheet.spacing
    icon.width: Kirigami.Units.iconSizes.small
    icon.height: Kirigami.Units.iconSizes.small
    icon.color: highlighted ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor

    contentItem: IconLabel {
        spacing: control.spacing
        mirrored: control.mirrored
        display: control.display
        icon: control.icon
        text: control.text
        font: control.font
        color: control.highlighted ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
        opacity: control.enabled ? 1 : 0.5
    }

    background: Fill {
        control: control
        flat: control.flat
        lit: control.checked
        sunk: control.down
        accented: control.highlighted
    }
}
