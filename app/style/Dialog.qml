import QtQuick
import io.github.daaboulex.vkdaedalus.style
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

T.Dialog {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, contentWidth + leftPadding + rightPadding, implicitHeaderWidth, implicitFooterWidth)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, contentHeight + topPadding + bottomPadding + (implicitHeaderHeight > 0 ? implicitHeaderHeight + spacing : 0) + (implicitFooterHeight > 0 ? implicitFooterHeight + spacing : 0))
    padding: Sheet.padding * 2
    topPadding: Sheet.padding

    background: Rectangle {
        radius: Sheet.nested
        color: Kirigami.Theme.backgroundColor
        border.width: 1
        border.color: Qt.alpha(Kirigami.Theme.textColor, Sheet.highContrast ? Sheet.strongEdge : 0.18)
    }

    header: T.Control {
        visible: control.title !== ""
        implicitWidth: implicitContentWidth + leftPadding + rightPadding
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        padding: Sheet.padding * 2
        bottomPadding: 0

        contentItem: Item {
            implicitWidth: title.implicitWidth + (close.visible ? close.implicitWidth + Sheet.spacing : 0)
            implicitHeight: Math.max(title.implicitHeight, close.visible ? close.implicitHeight : 0)

            Label {
                id: title

                anchors.left: parent.left
                anchors.right: close.visible ? close.left : parent.right
                anchors.rightMargin: close.visible ? Sheet.spacing : 0
                anchors.verticalCenter: parent.verticalCenter
                text: control.title
                elide: Text.ElideRight
                font.bold: true
            }

            ToolButton {
                id: close

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: buttons.count === 0
                text: "Close"
                icon.name: "window-close"
                display: T.AbstractButton.IconOnly
                onClicked: control.reject()
            }
        }
    }

    footer: DialogButtonBox {
        id: buttons

        visible: count > 0
    }

    T.Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.4)
    }

    T.Overlay.modeless: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.12)
    }
}
