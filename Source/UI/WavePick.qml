import QtQuick

Flow {
    id: selectors
    readonly property var snap: backend.info
    width: parent.width; spacing: 7
    Caption { text: qsTr("INSTRUMENT"); height: 30 }
    Pick { model: selectors.snap.tracks; currentIndex: selectors.snap.active; op: "select"; width: 145 }
    Caption { text: qsTr("LAYER"); height: 30; leftPadding: 6 }
    Pick { model: selectors.snap.layers; currentIndex: selectors.snap.layer; op: "layer"; width: 145 }
    Caption { text: qsTr("WAVESAMPLE"); height: 30; leftPadding: 6 }
    Pick { model: selectors.snap.waves; currentIndex: selectors.snap.wave; op: "wave"; width: 155 }
    KeyButton { text: qsTr("Hear"); tip: qsTr("Hold to audition at the original pitch"); enabled: selectors.snap.frames>0; lit: pressed; onPressedChanged: backend.run("preview",pressed?1:0) }
}
