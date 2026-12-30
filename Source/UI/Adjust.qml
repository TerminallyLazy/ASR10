import QtQuick
import QtQuick.Controls

SpinBox {
    id: adjust
    property string op: ""
    property int param: -1
    onValueModified: {
        if (param >= 0) backend.setValue(param,value)
        else if (op) backend.run(op,value)
    }
    implicitWidth: Math.max(98, String(to).length*9+60)
    implicitHeight: 30
    editable: true
    wheelEnabled: true
    font.pixelSize: 12
    contentItem: TextInput {
        id: entry
        text: adjust.displayText
        color: "#9de7ea"
        font.family: "monospace"; font.pixelSize: 12
        horizontalAlignment: Qt.AlignHCenter
        verticalAlignment: Qt.AlignVCenter
        selectByMouse: true
        validator: adjust.validator
        inputMethodHints: Qt.ImhFormattedNumbersOnly
        onActiveFocusChanged: {
            backend.blockKeys(activeFocus)
            if (activeFocus) selectAll()
        }
        Keys.onEscapePressed: { text = adjust.displayText; adjust.focus = false }
        Keys.onReturnPressed: event => { event.accepted=false; Qt.callLater(() => adjust.focus = false) }
    }
    background: Rectangle { color: "#14191e"; radius: 4; border.color: entry.activeFocus ? "#83d4d9" : "#374048" }
    down.indicator: Keycap { text: "−"; dim: adjust.down.pressed; x: 0 }
    up.indicator: Keycap { text: "+"; dim: adjust.up.pressed; x: adjust.width-width }
    component Keycap: Caption {
        property bool dim: false
        width: 24; height: adjust.height
        leftPadding: 6; rightPadding: 6
        font.pixelSize: 15; color: dim ? "#83e4e7" : "#bac4cc"
        horizontalAlignment: Text.AlignHCenter
    }
}
