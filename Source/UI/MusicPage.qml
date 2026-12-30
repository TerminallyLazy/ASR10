import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ASR 1.0

Sheet {
    id: page
    readonly property bool roll: area==="Sequence"
    readonly property bool song: area==="Song"
    readonly property bool mixer: area==="Mixer"
    readonly property var grids: ["Tick","1/64","1/32T","1/32","1/16T","1/16","1/8T","1/8","1/4T","1/4","1/2","1/1"]
    readonly property var types: [176,160,208,224]
    readonly property var names: ["Controller","Poly pressure","Pressure","Pitch bend"]
    readonly property var selected: s.steps[s.step] ?? ({sequence:s.current,rep:1,mask:0})
    property bool timing: false
    property bool events: false
    property bool tools: false
    property int newSeq: s.current
    property int repeats: 1
    property int editAmount: 1
    function rollView(delta,span) { backend.run("rollView",span,s.rollFirst+delta) }
    function updateEvent(a,b,c,d) { backend.eventEdit(s.event,a,b,c,d) }
    Flow {
        width: parent.width; spacing: 7
        Heading { text: page.s.song ? qsTr("SONG"):qsTr("SEQUENCE") }
        Pick { model: page.s.sequences; currentIndex: page.s.current; op: "sequence"; width: 154 }
        KeyButton { text: page.s.song ? page.s.songName+qsTr("  •  Exit song") : qsTr("Song mode"); op: "song"; arg: !page.s.song; lit: page.s.song }
        Caption { text: qsTr("MIDI SONG SELECT"); height: 30; visible: page.song }
        Adjust { value: page.s.songNumber; from: 0; to: 127; op: "songNumber"; visible: page.song }
        KeyButton { text: qsTr("New"); visible: page.roll; op: "CREATE NEW SEQUENCE"; objectName: "newSequence" }
        KeyButton { text: qsTr("Copy"); visible: page.roll; op: "COPY SEQUENCE" }
        KeyButton { text: qsTr("Delete"); visible: page.roll; op: "DELETE SEQUENCE"; enabled: !page.s.song }
        KeyButton { text: qsTr("Rename"); op: "rename"; arg: 4 }
        Caption { text: qsTr("BPM"); height: 30 }
        Adjust { value: page.s.tempo; from: 20; to: 250; param: 6000 }
        KeyButton { text: qsTr("Tap"); op: "tap" }
        Caption { text: qsTr("BARS"); height: 30; visible: !page.s.song }
        Adjust { value: page.s.bars; from: 1; to: 999; param: 6001; visible: !page.s.song }
        KeyButton { text: qsTr("Timing / record"); lit: page.timing; onClicked: {backend.choosePage(1);page.timing=!page.timing} }
        KeyButton { text: qsTr("Demo"); visible: page.roll; op: "demo"; tip: qsTr("Add an original rhythm sequence") }
    }
    Params { visible: page.timing && page.s.page===1 }
    Flow {
        width: parent.width; spacing: 7; visible: page.roll
        Heading { text: page.s.song ? qsTr("SONG TRACK"):qsTr("TRACK") }
        Pick { model: page.s.tracks; currentIndex: page.s.active; op: "select"; width: 138 }
        Caption { height: 30; text: qsTr("GRID") }
        Pick { width: 83; model: page.grids; currentIndex: page.s.stepSize; op: "stepSize" }
        KeyButton { text: qsTr("Step input"); lit: page.s.stepInput; op: "stepInput" }
        KeyButton { text: qsTr("Quantize"); op: "QUANTIZE TRACK" }
        KeyButton { text: "‹"; size: 17; onClicked: page.rollView(-page.s.rollBars,page.s.rollBars) }
        KeyButton { text: qsTr("Bar %1").arg(page.s.rollFirst+1); tip: qsTr("Go to playhead"); onClicked: backend.run("rollView",page.s.rollBars,Math.floor((page.s.playing?page.m.tick:page.s.cursor)/page.s.barTicks)) }
        KeyButton { text: "›"; size: 17; onClicked: page.rollView(page.s.rollBars,page.s.rollBars) }
        KeyButton { text: "−"; onClicked: page.rollView(0,page.s.rollBars*2) }
        KeyButton { text: "+"; onClicked: page.rollView(0,Math.floor(page.s.rollBars/2)) }
        KeyButton { text: qsTr("Event list"); lit: page.events; onClicked: page.events=!page.events }
        KeyButton { text: qsTr("Track tools"); lit: page.tools; onClicked: page.tools=!page.tools }
    }
    Flow {
        width: parent.width; spacing: 7; visible: page.roll && page.tools
        KeyButton { text: qsTr("Copy"); op: "COPY TRACK" }
        KeyButton { text: qsTr("Paste"); op: "PASTE TRACK" }
        KeyButton { text: qsTr("Erase"); op: "ERASE TRACK" }
        Caption { text: qsTr("SOURCE"); height: 30 }
        Pick { model: page.s.tracks; currentIndex: page.s.transfer; op: "transfer"; width: 142 }
        KeyButton { text: qsTr("Merge"); op: "MERGE TWO TRACKS" }
        Adjust { id: amount; from: -9999; to: 9999; value: page.editAmount; onValueModified: page.editAmount=value }
        KeyButton { text: qsTr("Transpose"); op: "TRANSPOSE TRACK"; arg: page.editAmount }
        KeyButton { text: qsTr("Velocity %"); op: "SCALE EVENT"; arg: page.editAmount }
        KeyButton { text: qsTr("Shift ticks"); op: "SHIFT TRACK BY CLOCKS"; arg: page.editAmount }
        Pick { id: append; model: page.s.sequences; currentIndex: page.s.current }
        KeyButton { text: qsTr("Append sequence"); op: "APPEND SEQUENCE"; arg: append.currentIndex; enabled: !page.s.song }
    }
    ScopeView {
        objectName: "roll"; visible: page.roll
        host: backend; kind: 1; width: parent.width; height: Math.max(224,Math.min(466,page.height-172))
    }
    Flow {
        width: parent.width; spacing: 7; visible: page.roll
        Caption { height: 30; text: qsTr("POS") }
        Adjust { value: page.s.cursor; from: 0; to: page.s.totalTicks-1; op: "seek" }
        KeyButton { text: "‹"; size: 17; op: "nextEvent"; arg: -1 }
        KeyButton { text: "›"; size: 17; op: "nextEvent"; arg: 1 }
        Caption { height: 30; text: page.s.event<0?qsTr("Draw notes • drag to move / resize • right-click to remove • wheel scrolls • Shift + wheel pans"):page.s.eventType===144?page.keyName(page.s.eventNote):page.names[page.types.indexOf(page.s.eventType)] || "MIDI" }
        Row {
            visible: page.s.event>=0; spacing: 6
            Caption { text: qsTr("TIME"); height: 30 }
            Adjust { from: 0; to: page.s.totalTicks-1; value: page.s.eventTick; onValueModified: page.updateEvent(value,page.s.eventNote,page.s.eventLength,page.s.eventVelocity) }
            Caption { text: qsTr("KEY / DATA"); height: 30 }
            Adjust { from: 0; to: 127; value: page.s.eventNote; onValueModified: page.updateEvent(page.s.eventTick,value,page.s.eventLength,page.s.eventVelocity) }
            Caption { text: qsTr("LEN"); height: 30 }
            Adjust { from: 1; to: page.s.totalTicks; value: page.s.eventLength; onValueModified: page.updateEvent(page.s.eventTick,page.s.eventNote,value,page.s.eventVelocity) }
            Caption { text: qsTr("VAL"); height: 30 }
            Adjust { from: 0; to: 127; value: page.s.eventVelocity; onValueModified: page.updateEvent(page.s.eventTick,page.s.eventNote,page.s.eventLength,value) }
            KeyButton { text: qsTr("Delete"); op: "deleteEvent" }
        }
    }
    Flow {
        width: parent.width; spacing: 7; visible: page.roll && page.events
        Pick { model: page.names; id: type; currentIndex: 0 }
        Caption { text: qsTr("DATA"); height: 30 }
        Adjust { id: data1; from: 0; to: 127; value: 1 }
        Caption { text: qsTr("VALUE"); height: 30 }
        Adjust { from: 1; to: 127; value: page.s.velocity; op: "vel" }
        KeyButton { text: qsTr("Insert at POS"); onClicked: backend.run("addEvent",page.types[type.currentIndex],data1.value) }
        KeyButton { text: qsTr("Remove type from track"); op: "FILTER EVENT"; arg: page.types[type.currentIndex] }
    }
    ListView {
        visible: page.roll && page.events
        width: parent.width; height: 154; clip: true; spacing: 2
        model: visible ? backend.events : []
        ScrollBar.vertical: ScrollBar {}
        delegate: KeyButton {
            required property var modelData
            width: ListView.view.width-12; lit: page.s.event===modelData.index
            text: modelData.text; op: "event"; arg: modelData.index
        }
    }
    Flow {
        visible: page.song; width: parent.width; spacing: 7
        Heading { text: qsTr("SONG STEPS   %1 / 99").arg(page.s.steps.length) }
        Pick { model: page.s.sequences; currentIndex: page.newSeq; onActivated: n => page.newSeq=n }
        Caption { text: qsTr("REPEATS"); height: 30 }
        Adjust { from: 1; to: 63; value: page.repeats; onValueModified: page.repeats=value }
        KeyButton { text: qsTr("Add step"); objectName: "addStep"; lit: true; onClicked: backend.run("stepAdd",page.newSeq,page.repeats) }
        KeyButton { text: qsTr("Replace"); enabled: page.s.steps.length>0; onClicked: backend.run("stepSet",page.newSeq,page.repeats) }
        KeyButton { text: "↑"; op: "stepMove"; arg: -1 }
        KeyButton { text: "↓"; op: "stepMove"; arg: 1 }
        KeyButton { text: qsTr("Remove"); op: "stepDelete" }
        KeyButton { text: qsTr("Save song"); fileOp: "song" }
    }
    Caption {
        visible: page.song; width: parent.width; wrapMode: Text.Wrap
        text: qsTr("Arrange your sequences below. Enable Song mode to play the chain and record eight independent overlay tracks. Amber buttons mute that sequence track for one step.")
    }
    Column {
        width: parent.width; visible: page.song; spacing: 4
        Repeater {
            model: page.song?page.s.steps.length:0
            delegate: Rectangle {
                id: stepRow
                required property int index
                readonly property var entry: page.s.steps[index] ?? ({name:"",rep:1,mask:0})
                readonly property bool playingNow: page.s.song && page.s.playing && page.m.step===index
                width: parent.width; height: 44; color: playingNow?"#213a32":"#20262b"; radius: 5
                RowLayout {
                    anchors.fill: parent; anchors.margins: 7; spacing: 5
                    Caption { text: String(stepRow.index+1).padStart(2,"0"); horizontalAlignment: Text.AlignHCenter; Layout.preferredWidth: 32 }
                    KeyButton {
                        Layout.fillWidth: true; lit: page.s.step===stepRow.index; text: stepRow.entry.name
                        onClicked: { backend.run("stepSelect",stepRow.index);page.newSeq=stepRow.entry.sequence;page.repeats=stepRow.entry.rep }
                    }
                    Caption { text: (stepRow.playingNow?(page.m.rep+1)+" / ":"×  ")+stepRow.entry.rep; Layout.preferredWidth: 68; horizontalAlignment: Text.AlignHCenter }
                    Caption { text: qsTr("MUTE"); Layout.rightMargin: 7 }
                    Repeater {
                        model: 8
                        delegate: KeyButton {
                            required property int index
                            text: (index+1).toString(); tip: page.s.tracks[index]; tint: "#f3b678"
                            lit: !!(stepRow.entry.mask & (1<<index)); onClicked: { backend.run("stepSelect",stepRow.index);backend.run("stepMute",index) }
                        }
                    }
                }
            }
        }
    }
    Row {
        width: parent.width; visible: page.mixer; spacing: 6
        Repeater {
            model: page.mixer?8:0
            delegate: Rectangle {
                id: chan
                required property int index
                readonly property var strip: page.s.mix[index]
                function mix(n,v) { backend.run("mix",index*10+n,v) }
                width: (parent.width-42)/8; height: Math.max(304, Math.min(page.height-100,460))
                radius: 6; color: page.s.active===index?"#203034":"#21272d"; border.color: "#374147"
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 7; spacing: 5
                    KeyButton { Layout.fillWidth: true; text: (chan.index+1)+"  "+chan.strip.name; lit: !!(page.s.selected & (1<<chan.index)); size: 11; op: "select"; arg: chan.index }
                    Pick { Layout.fillWidth: true; Layout.minimumWidth: 54; model: ["Wave","Bus 1","Bus 2","Bus 3","Aux 1","Aux 2","Aux 3"]; currentIndex: chan.strip.out; onActivated: n => chan.mix(2,n) }
                    Caption { Layout.alignment: Qt.AlignHCenter; text: chan.strip.pan===0?qsTr("CENTER"):(chan.strip.pan<0?"L  ":"R  ")+Math.abs(chan.strip.pan) }
                    Slider { Layout.fillWidth: true; from: -99; to: 99; stepSize: 1; value: chan.strip.pan; onMoved: chan.mix(1,value) }
                    RowLayout {
                        Layout.fillHeight: true; Layout.alignment: Qt.AlignHCenter; spacing: 8
                        Slider { Layout.fillHeight: true; Layout.minimumHeight: 60; orientation: Qt.Vertical; from: 0; to: 99; stepSize: 1; value: chan.strip.level; onMoved: chan.mix(0,value) }
                        Level { Layout.fillHeight: true; Layout.topMargin: 8; Layout.bottomMargin: 8; upright: true; peak: page.m.levels[chan.index] }
                    }
                    Caption { Layout.alignment: Qt.AlignHCenter; text: chan.strip.level; color: "#b4e8e7" }
                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        KeyButton { text: "M"; tint: "#f2b874"; lit: !!chan.strip.mute; onClicked: chan.mix(3,!chan.strip.mute) }
                        KeyButton { text: "S"; lit: !!chan.strip.solo; onClicked: chan.mix(4,!chan.strip.solo) }
                    }
                }
            }
        }
    }
    KeyButton { text: qsTr("Track parameters"); visible: page.mixer; onClicked: backend.choosePage(13) }
    Params { visible: page.mixer && page.s.page===13 }
}
