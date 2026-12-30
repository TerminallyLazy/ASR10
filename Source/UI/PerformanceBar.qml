import QtQuick
import QtQuick.Layouts

Rectangle {
    id: strip
    color: "#1c2025"
    readonly property var snap: backend.info
    readonly property var activity: backend.meters
    readonly property bool full: height>90
    RowLayout {
        anchors.fill: parent; anchors.margins: 12; anchors.leftMargin: 17; anchors.rightMargin: 17
        spacing: 14
        ColumnLayout {
            Layout.fillWidth: true; spacing: 11
            RowLayout {
                Layout.fillWidth: true; spacing: 6
                Repeater {
                    model: 8
                    delegate: Rectangle {
                        id: track
                        required property int index
                        readonly property bool current: strip.snap.active===index
                        readonly property bool lit: !!(strip.snap.selected & (1<<index))
                        Layout.fillWidth: true; Layout.preferredWidth: 120; Layout.preferredHeight: strip.full?64:52
                        color: over.hovered ? "#344049" : lit ? "#243539" : "#24292f"
                        radius: 5; border.color: lit ? "#548381" : "#353b42"
                        Caption { x: 10; y: 7; text: "0"+(index+1); color: track.lit?"#83d9d8":"#85919b"; font.pixelSize: 10 }
                        Level { anchors.right: parent.right; anchors.rightMargin: 10; y: 12; peak: strip.activity.levels[index] || 0; width: parent.width-44 }
                        Caption {
                            x: 10; y: 21; height: parent.height-26; width: parent.width-17; text: strip.snap.tracks[index] || qsTr("Empty")
                            color: !strip.snap.tracks[index]?"#818991":track.lit?"#a9f1ed":"#d2d9df"; font.pixelSize: Math.min(14,Math.max(10,width/8))
                        }
                        HoverHandler { id: over; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: event => backend.run("panelSelect",index,!!(event.modifiers & Qt.ShiftModifier)) }
                    }
                }
            }
            RowLayout {
                visible: strip.full; Layout.fillWidth: true; spacing: 6
                Caption { text: qsTr("INSTRUMENT"); visible: strip.width>980 }
                Pick { model: backend.library; currentIndex: strip.snap.libraryIndex; op: "sound"; Layout.fillWidth: true; Layout.preferredWidth: 216; Layout.minimumWidth: 126; Layout.maximumWidth: 216 }
                KeyButton { text: qsTr("Load"); op: "sound"; arg: strip.snap.libraryIndex; visible: strip.width>1190 }
                Item { Layout.fillWidth: true }
                Caption { text: qsTr("OCT") }
                KeyButton { text: "−"; op: "octave"; arg: strip.snap.octave-1 }
                Caption { text: strip.snap.octave>0?"+"+strip.snap.octave:strip.snap.octave; color: "#a6dfe0"; Layout.preferredWidth: 21; horizontalAlignment: Text.AlignHCenter }
                KeyButton { text: "+"; op: "octave"; arg: strip.snap.octave+1 }
                Caption { text: qsTr("VEL"); visible: strip.width>1080; Layout.leftMargin: 9 }
                Adjust { visible: strip.width>1080; value: strip.snap.velocity; from: 1; to: 127; op: "vel" }
                KeyButton { text: qsTr("Sustain"); lit: strip.snap.sustain; op: "sustain" }
                Item { Layout.fillWidth: true }
                Caption { text: qsTr("FX") }
                Pick { model: backend.effectNames; currentIndex: strip.snap.fx-1; param: 1000; offset: 1; Layout.fillWidth: true; Layout.preferredWidth: 205; Layout.minimumWidth: 126; Layout.maximumWidth: 205 }
                KeyButton { text: qsTr("Bypass"); lit: !!strip.snap.bypass; onClicked: backend.setValue(29,!strip.snap.bypass) }
            }
        }
    }
}
