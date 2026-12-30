import QtQuick
import QtQuick.Controls
import ASR 1.0

Sheet {
    id: page
    readonly property bool tape: area==="Audio"
    property int processIndex: 0
    property int amount: 100
    readonly property int mid: Math.floor((s.start+s.end)/2)
    readonly property var sources: ["Input dry","Input + FX","Main out"]
    readonly property var targets: ["Instrument","WaveSample","Audio track","New wave","New layer"]
    readonly property var sides: ["Left / A","Right / B","Stereo A+B"]
    readonly property int chosen: Math.max(s.audioSide,0)
    function changeProcess(n) {
        processIndex=n
        amount=n===24?s.rate:n===25?120:n===16?2:n===14?50:n>=17 && n<=23?10:100
    }
    Flow {
        width: parent.width; spacing: 7
        Heading { text: page.tape?qsTr("AUDIO TRACKS"):qsTr("SAMPLE") }
        Pick { width: 134; model: page.sources; currentIndex: page.s.source; param: 20 }
        Pick { width: 129; model: page.sides; currentIndex: page.s.side; param: 21 }
        Pick { visible: !page.tape; width: 138; model: page.targets; currentIndex: page.s.destination; param: 27 }
        Column {
            spacing: 4; topPadding: 8
            Level { peak: page.s.source===2?page.m.left:page.m.inL; height: 5 }
            Level { peak: page.s.source===2?page.m.right:page.m.inR; height: 5 }
        }
        KeyButton { text: qsTr("Source setup"); lit: page.s.page===14; onClicked: backend.choosePage(14) }
        KeyButton {
            visible: !page.tape || page.s.sample>0; objectName: "sampleAction"
            text: page.s.sample===3?qsTr("Assign %1").arg(page.s.rootName):page.s.sample===2?qsTr("■  End capture"):page.s.sample===4?qsTr("Check level"):qsTr("●  Sample")
            op: "sample"; tint: "#ff9c8a"; lit: true
        }
        KeyButton { visible: page.s.sample>0; text: qsTr("Discard"); op: "cancelSample" }
        Caption { visible: [2,3].includes(page.s.sample); height: 30; text: page.s.sample===3?qsTr("Play root key"):page.m.capture===1?qsTr("Waiting for signal"):Number(page.m.frames/page.s.rate).toFixed(2)+" s"; color: "#f8c080" }
    }
    Params { visible: page.s.page===14 }
    Flow {
        width: parent.width; spacing: 9; visible: page.tape
        Repeater {
            model: 2
            delegate: Row {
                id: sideStrip
                required property int index
                spacing: 5
                KeyButton { text: sideStrip.index===0?"A":"B"; op: "audio"; arg: sideStrip.index; lit: page.chosen===sideStrip.index }
                KeyButton { text: qsTr("Arm"); lit: !!(page.s.sides & (1<<sideStrip.index)); tint: "#fc8675"; op: "armAudio"; arg: sideStrip.index }
                KeyButton { text: qsTr("Monitor"); lit: !!(page.s.monitor & (1<<sideStrip.index)); op: "monitor"; arg: sideStrip.index; enabled: page.s.source!==2 }
            }
        }
        Caption { text: qsTr("POS"); height: 30 }
        Adjust { from: 0; to: page.s.totalTicks-1; value: page.s.cursor; op: "seek" }
        Pick { visible: page.s.song; width: 140; model: ["Record audio","Record mix + pan"]; currentIndex: page.s.songRecording; param: 41 }
        KeyButton { text: qsTr("Import clip"); fileOp: "audioTrack" }
        KeyButton { text: qsTr("Record here"); enabled: page.s.sides!==0 && !page.s.playing; onClicked: { if(!page.s.armed)backend.run("record");backend.run("play") } }
    }
    Caption {
        visible: page.tape; width: parent.width; wrapMode: Text.Wrap
        text: page.s.mixRecording?qsTr("Mix recording · Move the armed track’s Mix and Pan controls to write changes."):qsTr("Arm A or B, or both for stereo. Record here starts at POS in the selected sequence or song. Enable Monitor only with safe input levels and headphones.")
    }
    Flow {
        width: parent.width; spacing: 7; visible: page.tape
        Heading { text: (page.chosen?"B":"A")+qsTr("  /  CLIPS") }
        Pick { width: 238; model: page.s.clips; currentIndex: page.s.clip; op: "clip" }
        KeyButton { text: qsTr("Move to POS"); op: "clipStart"; enabled: page.s.clips.length>0 }
        KeyButton { text: qsTr("Rename"); op: "rename"; arg: 5; enabled: page.s.clips.length>0 }
        KeyButton { text: qsTr("Save WAV"); fileOp: "clip"; enabled: page.s.clips.length>0 }
        KeyButton { text: qsTr("Delete clip"); op: "DELETE AUDIOSAMPLE"; enabled: page.s.clips.length>0 }
        KeyButton { text: qsTr("Copy track"); op: "COPY AUDIO TRACK" }
        KeyButton { text: qsTr("Paste track"); op: "PASTE AUDIO TRACK" }
        KeyButton { text: qsTr("Erase track"); op: "ERASE AUDIO TRACK" }
        KeyButton { text: qsTr("Clear mix moves"); op: "ERASE AUDIO TRACK MIX" }
        KeyButton { text: qsTr("Track settings"); lit: page.s.page===16; onClicked: backend.run("audio",page.chosen) }
    }
    Params { visible: page.tape && page.s.page===16 }
    WavePick { visible: !page.tape }
    ScopeView {
        objectName: "waveform"
        visible: !page.tape && page.s.frames>0
        host: backend; width: parent.width; height: Math.max(152,Math.min(304,page.height*0.41))
    }
    Flow {
        width: parent.width; spacing: 7; visible: !page.tape && page.s.frames>0
        Caption { text: page.s.hz+" Hz  •  "+(page.s.channels===1?qsTr("Mono"):qsTr("Stereo"))+"  •  "+(page.s.frames/Math.max(1,page.s.hz)).toFixed(3)+" s  •  "+page.keyName(page.s.root); height: 30 }
        KeyButton { text: "−"; enabled: page.s.zoom>1; onClicked: backend.run("zoom",Math.floor(page.s.zoom/2),page.mid) }
        KeyButton { text: page.s.zoom+"×"; op: "zoom"; arg: 1 }
        KeyButton { text: "+"; onClicked: backend.run("zoom",page.s.zoom*2,page.mid) }
        Slider { visible: page.s.zoom>1; height: 30; width: 140; from: 0; to: page.s.frames-page.s.frames/page.s.zoom; value: page.s.viewStart; onMoved: backend.run("scroll",Math.floor(value)) }
        Adjust { from: 0; to: Math.max(0,page.s.frames-1); value: page.s.start; onValueModified: backend.region(value,page.s.end) }
        Caption { text: "→"; height: 30 }
        Adjust { from: 1; to: Math.max(1,page.s.frames); value: page.s.end; onValueModified: backend.region(page.s.start,value) }
        KeyButton { text: qsTr("All"); onClicked: backend.region(0,page.s.frames) }
        KeyButton { text: qsTr("Set bounds"); op: "sampleRegion" }
        KeyButton { text: qsTr("Set loop"); op: "loopRegion" }
    }
    Flow {
        width: parent.width; spacing: 7; visible: !page.tape
        Pick { objectName: "process"; model: backend.operations; currentIndex: page.processIndex; width: 232; onActivated: n => page.changeProcess(n) }
        Caption { height: 30; text: page.processIndex===24?"Hz":page.processIndex===16?qsTr("Repeats"):page.processIndex>=17&&page.processIndex<=23?"ms":"%"; visible: amt.visible }
        Adjust { id: amt; from: 0; to: 384000; value: page.amount; onValueModified: page.amount=value; visible: [6,14,16,17,18,19,20,21,22,23,24,25].includes(page.processIndex) }
        KeyButton { text: qsTr("Apply"); lit: true; enabled: page.s.frames>0; onClicked: backend.run("operation",page.processIndex,page.amount) }
        KeyButton { text: qsTr("Import"); fileOp: "replaceWave" }
        KeyButton { text: qsTr("Add file"); fileOp: "addWave" }
        KeyButton { text: qsTr("Save WAV"); fileOp: "sample" }
        KeyButton { text: qsTr("Root = last key"); op: "assignRoot" }
        KeyButton { text: qsTr("Wave"); lit: page.s.page===11; onClicked: backend.choosePage(11) }
        KeyButton { text: qsTr("Pitch / range"); lit: page.s.page===7; onClicked: backend.choosePage(7) }
    }
    Caption { visible: !page.tape; width: parent.width; wrapMode: Text.Wrap; text: qsTr("Drag across the waveform for a region. Move the top handles for sample bounds and the bottom handles for loop points. Wheel zooms, right-click selects all.") }
    Params { visible: !page.tape && [7,11].includes(page.s.page) }
}
