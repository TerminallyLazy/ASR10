import QtQuick
import ASR 1.0

Sheet {
    id: page
    readonly property bool commandView: area==="Commands"
    readonly property bool editView: area==="Edit"
    readonly property bool effectView: area==="Effects"
    readonly property bool layerView: area==="Layers"
    readonly property var ops: backend.commands
    readonly property var pages: backend.pageNames
    function commandPage(n) { backend.run("commandPage",n) }
    Flow {
        visible: page.editView || page.commandView
        width: parent.width; spacing: 4
        Repeater {
            model: page.pages
            delegate: KeyButton {
                required property int index
                required property string modelData
                text: modelData; lit: page.s.page===index; size: 11
                onClicked: page.commandView ? page.commandPage(index) : backend.choosePage(index)
            }
        }
    }
    WavePick { visible: !page.effectView }
    Flow {
        width: parent.width; spacing: 7; visible: page.commandView
        Repeater {
            model: page.ops.length
            delegate: KeyButton {
                required property int index
                text: page.ops[index] ?? ""; lit: index===page.s.cmd
                onClicked: backend.run("command",index)
            }
        }
    }
    Flow {
        width: parent.width; spacing: 7; visible: page.commandView && page.s.operation>=0
        Heading { text: page.s.display }
        KeyButton { text: "−"; onClicked: {backend.key(7,true);backend.key(7,false)} }
        KeyButton { text: "+"; onClicked: {backend.key(6,true);backend.key(6,false)} }
        KeyButton { text: qsTr("Apply"); lit: true; onClicked: {backend.key(9,true);backend.key(9,false)} }
        KeyButton { text: qsTr("Cancel"); onClicked: {backend.key(8,true);backend.key(8,false)} }
    }
    Caption {
        width: parent.width; wrapMode: Text.Wrap; visible: page.commandView
        text: qsTr("Choose a command above, or browse with the panel arrows and press Enter. Use Sample for processing amounts and Sequence for track edits.")
    }
    Flow {
        width: parent.width; spacing: 7; visible: page.effectView
        Heading { text: qsTr("EFFECTS  /  %1").arg(page.s.fx) }
        Pick { model: backend.effectNames; currentIndex: page.s.fx-1; param: 1000; offset: 1; width: 198 }
        KeyButton { text: qsTr("Bypass"); lit: !!page.s.bypass; onClicked: backend.setValue(29,!page.s.bypass) }
        KeyButton { text: qsTr("Routing / source"); lit: page.s.page===15; onClicked: backend.choosePage(15) }
        KeyButton { text: qsTr("Parameters"); lit: page.s.page===3; onClicked: backend.choosePage(3) }
        KeyButton { text: qsTr("Reset"); op: "RESET EFFECT" }
        KeyButton { text: qsTr("To instrument"); op: "COPY FX TO INST" }
        KeyButton { text: qsTr("From instrument"); op: "COPY INST FX TO BANK" }
        KeyButton { text: qsTr("Save FX"); fileOp: "fx" }
        KeyButton { text: qsTr("Load FX"); fileOp: "open" }
    }
    Flow {
        width: parent.width; spacing: 7; visible: page.layerView
        Heading { text: qsTr("LAYER") }
        KeyButton { text: qsTr("New"); op: "CREATE NEW LAYER" }
        KeyButton { text: qsTr("Copy"); op: "COPY LAYER" }
        KeyButton { text: qsTr("Paste"); op: "PASTE LAYER" }
        KeyButton { text: qsTr("Rename"); op: "rename"; arg: 2 }
        KeyButton { text: qsTr("Delete"); op: "DELETE LAYER" }
        Heading { text: qsTr("   WAVESAMPLE") }
        KeyButton { text: qsTr("Add file"); fileOp: "addWave" }
        KeyButton { text: qsTr("Copy"); op: "COPY WAVESAMPLE" }
        KeyButton { text: qsTr("Paste"); op: "PASTE WAVESAMPLE" }
        KeyButton { text: qsTr("Rename"); op: "rename"; arg: 3 }
        KeyButton { text: qsTr("Delete"); op: "DELETE WAVESAMPLE" }
    }
    Row {
        width: parent.width; spacing: 24; visible: page.layerView
        Column {
            spacing: 4
            Caption { text: qsTr("PATCH SELECT     /     KEY DOWN                                    KEY UP"); height: 22 }
            Repeater {
                model: 4
                delegate: Row {
                    id: patch
                    required property int index
                    spacing: 3
                    KeyButton { width: 83; height: 26; text: ["Normal","Left","Right","Both"][patch.index]; lit: page.s.patch===patch.index; op: "patch"; arg: patch.index }
                    Repeater {
                        model: 16
                        delegate: KeyButton {
                            required property int index
                            width: 24; height: 26; text: (index%8+1).toString(); size: 11
                            enabled: index%8<page.s.layers.length
                            lit: !!((index>=8?page.s.masks[patch.index].up:page.s.masks[patch.index].down) & (1<<(index%8)))
                            tint: index<8 ? "#87dad9" : "#f1c28a"
                            onClicked: backend.run("assign",patch.index+(index>=8?4:0),index%8)
                        }
                    }
                }
            }
        }
        Column {
            width: Math.max(180,parent.width-548); spacing: 6
            Caption { text: qsTr("CUSTOM PITCH TABLE  /  CENTS"); height: 20 }
            Flow {
                width: parent.width; spacing: 6
                Adjust { from: 0; to: 127; value: page.s.rollKey; op: "rollKey" }
                Caption { text: page.keyName(page.s.rollKey); height: 30 }
                Adjust { from: -12700; to: 12700; value: page.s.tuneKey; op: "customTune" }
                KeyButton { text: qsTr("Repeat octave"); op: "EXTRAPOLATE PITCH TBL" }
                KeyButton { text: qsTr("Reset"); op: "DELETE PITCH TABLE" }
            }
            Flow {
                width: parent.width; spacing: 6
                KeyButton { text: qsTr("Layer"); lit: page.s.page===12; onClicked: backend.choosePage(12) }
                KeyButton { text: qsTr("Pitch / range"); lit: page.s.page===7; onClicked: backend.choosePage(7) }
                KeyButton { text: qsTr("Velocity / fades"); lit: page.s.page===9; onClicked: backend.choosePage(9) }
            }
        }
    }
    ScopeView {
        objectName: "envelope"
        visible: !page.commandView && page.s.page>=4 && page.s.page<=6
        host: backend; kind: 2; width: parent.width; height: 150
    }
    Caption { text: qsTr("No WaveSample selected. Add a layer or load an instrument first."); visible: !page.commandView && !backend.fields.length && page.s.page!==17 }
    KeyButton { text: qsTr("Edit song steps"); visible: !page.commandView && page.s.page===17; onClicked: page.open("Song") }
    Params { visible: !page.commandView }
}
