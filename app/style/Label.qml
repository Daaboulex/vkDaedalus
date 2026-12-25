import QtQuick
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

T.Label {
    color: enabled ? Kirigami.Theme.textColor : Kirigami.Theme.disabledTextColor
    linkColor: Kirigami.Theme.linkColor
}
