import QtQuick
import QtQuick.Controls

Button {
    id: key
    property bool lit: false
    property bool flatKey: false
    property color tint: "#80dedc"
    property string tip: ""
    property int size: 12
    property string op: ""
    property int arg: 0
    property string fileOp: ""
    implicitWidth: Math.max(29, label.implicitWidth + 22)
    implicitHeight: 30
    padding: 0
    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    opacity: enabled ? 1 : 0.38
    onClicked: {
        if (op) backend.run(op, arg)
        if (fileOp) backend.file(fileOp)
    }
    ToolTip.visible: hovered && tip !== ""
    ToolTip.delay: 550
    ToolTip.text: Qt.platform.os==="osx" ? tip.replace(/Ctrl\+/g,"⌘+") : tip
    contentItem: Text {
        id: label
        text: key.text
        font.pixelSize: key.size
        font.weight: Font.DemiBold
        color: key.lit ? key.tint : key.hovered ? "#ffffff" : "#d8dcdf"
        verticalAlignment: Text.AlignVCenter
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        topPadding: key.down ? 2 : 0
    }
    background: Rectangle {
        radius: 4
        color: key.down ? "#121518" : key.lit ? Qt.alpha(key.tint,key.hovered ? 0.22 : 0.12) : key.hovered ? "#373f46" : key.flatKey ? "transparent" : "#292e33"
        border.color: key.lit ? Qt.alpha(key.tint,0.48) : key.flatKey ? "transparent" : key.hovered ? "#606974" : "#3a4147"
    }
}
