import QtQuick
import io.github.daaboulex.vkdaedalus.style
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

T.ComboBox {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, implicitContentHeight + topPadding + bottomPadding, implicitIndicatorHeight + topPadding + bottomPadding)
    leftPadding: Sheet.padding + (mirrored ? indicator.width + spacing : 0)
    rightPadding: Sheet.padding + (mirrored ? 0 : indicator.width + spacing)
    spacing: Sheet.spacing
    implicitContentWidthPolicy: T.ComboBox.WidestText

    delegate: ItemDelegate {
        required property var model
        required property int index

        width: ListView.view.width
        text: control.textRole ? (Array.isArray(control.model) ? model.modelData[control.textRole] : model[control.textRole]) : model.modelData
        highlighted: control.highlightedIndex === index
    }

    indicator: Chevron {
        x: control.mirrored ? Sheet.padding : control.width - width - Sheet.padding
        y: (control.height - height) / 2
        ink: Kirigami.Theme.textColor
        opacity: control.enabled ? 0.8 : 0.4
    }

    contentItem: T.TextField {
        text: control.editable ? control.editText : control.displayText
        enabled: control.editable
        autoScroll: control.editable
        readOnly: control.down
        inputMethodHints: control.inputMethodHints
        validator: control.validator
        selectByMouse: control.selectTextByMouse
        font: control.font
        color: control.Kirigami.Theme.textColor
        selectionColor: control.Kirigami.Theme.highlightColor
        selectedTextColor: control.Kirigami.Theme.highlightedTextColor
        verticalAlignment: TextInput.AlignVCenter
        opacity: control.enabled ? 1 : 0.5
    }

    background: Fill {
        implicitWidth: Sheet.height * 3
        control: control
        sunk: control.down
    }

    popup: T.Popup {
        y: control.height + 2
        width: control.width
        height: Math.min(contentItem.implicitHeight + topPadding + bottomPadding, control.Window.height - topMargin - bottomMargin)
        topMargin: Sheet.spacing
        bottomMargin: Sheet.spacing
        padding: Sheet.spacing

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.delegateModel
            currentIndex: control.highlightedIndex
            highlightMoveDuration: 0

            T.ScrollBar.vertical: ScrollBar {}
        }

        background: Rectangle {
            radius: Sheet.nested
            color: Kirigami.Theme.backgroundColor
            border.width: 1
            border.color: Qt.alpha(Kirigami.Theme.textColor, Sheet.highContrast ? Sheet.strongEdge : 0.18)
        }
    }
}
