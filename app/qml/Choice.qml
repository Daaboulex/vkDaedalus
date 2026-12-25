import QtQuick
import QtQuick.Controls as Controls

Controls.ComboBox {
    required property string chosen
    required property var choices
    readonly property int chosenIndex: choices.findIndex(offered => offered.value === chosen)

    signal picked(string value)

    function showChosen() {
        currentIndex = Qt.binding(() => chosenIndex);
    }

    model: choices
    textRole: "text"
    valueRole: "value"
    currentIndex: chosenIndex
    onModelChanged: showChosen()
    onActivated: {
        picked(currentValue);
        showChosen();
    }
}
