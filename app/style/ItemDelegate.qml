import QtQuick
import io.github.daaboulex.vkdaedalus.style
import QtQuick.Controls.impl
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

T.ItemDelegate {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, implicitContentHeight + topPadding + bottomPadding, implicitIndicatorHeight + topPadding + bottomPadding)
    horizontalPadding: Sheet.padding
    verticalPadding: Math.ceil(Sheet.padding / 2)
    spacing: Sheet.spacing
    icon.width: Kirigami.Units.iconSizes.small
    icon.height: Kirigami.Units.iconSizes.small
    icon.color: Kirigami.Theme.textColor
    Kirigami.Theme.inherit: Sheet.accentedRows
    Kirigami.Theme.highlightedTextColor: Sheet.accentedRows ? undefined : control.palette.windowText

    contentItem: IconLabel {
        spacing: control.spacing
        mirrored: control.mirrored
        display: control.display
        alignment: control.display === IconLabel.IconOnly || control.display === IconLabel.TextUnderIcon ? Qt.AlignCenter : Qt.AlignLeft
        icon: control.icon
        text: control.text
        font: control.font
        color: Kirigami.Theme.textColor
        opacity: control.enabled ? 1 : 0.5
    }

    background: Fill {
        control: control
        flat: true
        lit: control.highlighted
        accented: Sheet.accentedRows && control.highlighted
        sunk: control.down
    }
}
