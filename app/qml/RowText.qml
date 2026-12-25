import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
    id: rowText

    property string title: ""
    property string subtitle: ""

    spacing: 0

    Controls.Label {
        Layout.fillWidth: true
        text: rowText.title
        elide: Text.ElideRight
    }
    Controls.Label {
        Layout.fillWidth: true
        visible: rowText.subtitle !== ""
        text: rowText.subtitle
        elide: Text.ElideRight
        color: Kirigami.Theme.disabledTextColor
    }
}
