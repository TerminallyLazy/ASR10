import QtQuick
import QtQuick.Controls

ComboBox {
    id: pick
    property string op: ""
    property int param: -1
    property int offset: 0
    onActivated: index => {
        if (param >= 0) backend.setValue(param, index+offset)
        else if (op) backend.run(op, index+offset)
    }
    implicitHeight: 30
    implicitWidth: 165
    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    leftPadding: 10
    rightPadding: 23
    opacity: enabled ? 1 : 0.45
    font.pixelSize: 12
    contentItem: Caption {
        text: pick.displayText
        color: "#e0eaec"
        font.pixelSize: 12
    }
    background: Rectangle {
        color: "#14181c"; radius: 4
        border.color: pick.hovered ? "#78c7c8" : "#3b434a"
    }
    indicator: Caption { text: "▾"; font.pixelSize: 15; x: pick.width-18; anchors.verticalCenter: parent.verticalCenter }
    popup.onOpened: backend.blockKeys(true)
    popup.onClosed: backend.blockKeys(false)
}
