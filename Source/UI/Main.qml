import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as Native
import QtCore as Core
import ASR 1.0

ApplicationWindow {
    id: desk
    objectName: "desk"
    visible: true
    width: Math.max(minimumWidth, Math.min(1740,Screen.desktopAvailableWidth-42))
    height: Math.max(minimumHeight, Math.min(1020,Screen.desktopAvailableHeight-72))
    minimumWidth: 820; minimumHeight: 540
    title: (backend.modified ? "●  " : "")+s.bank+"   —   ASR-10"
    color: "#14171b"
    palette {
        window: "#22272c"; windowText: "#e1e5e8"; text: "#e3ebee"
        button: "#282e34"; buttonText: "#e4ecef"; base: "#151a1e"
        highlight: "#77cfd0"; highlightedText: "#10191d"
        mid: "#46535a"; light: "#606c74"; dark: "#161b20"
    }
    font.pixelSize: 13
    readonly property var s: backend.info
    readonly property var meters: backend.meters
    readonly property var tabs: ["Panel","Edit","Commands","Layers","Sample","Effects","Sequence","Song","Mixer","Audio","Disk","I/O","Help"]
    property string tab: "Panel"
    property bool showKeys: true
    property bool showLabels: false
    property bool hardware: false
    property bool closeOK: false
    property real zoom: 1
    readonly property bool panelMode: tab === "Panel"
    function openTab(name) {
        if (!tabs.includes(name)) return
        hardware=false
        if (activeFocusItem) focusBase.forceActiveFocus()
        const pages = {"Layers":12,"Effects":3,"Sequence":1,"I/O":2,"Audio":16,"Mixer":13}
        if (name === "Sample" && ![11,14].includes(s.page)) backend.choosePage(11)
        else if (pages[name] !== undefined && pages[name] !== s.page) backend.choosePage(pages[name])
        else if (name === "Edit" && s.mode !== 2) backend.choosePage(s.page)
        else if (name === "Commands" && s.mode !== 1) backend.run("commandPage",s.page)
        tab = name
    }
    function tap(code) { backend.key(code,true); backend.key(code,false) }
    onClosing: event => {
        event.accepted = closeOK
        if (!closeOK) backend.run("exit")
    }
    Connections {
        target: backend
        function onEditor(panel) { desk.openTab(panel) }
        function onAsk(text) { prompt.request("confirm",text,"","") }
        function onAskName(kind,current) { prompt.request("name",qsTr("Rename %1").arg(kind),kind,current) }
        function onManualPath(kind,suggestion) { prompt.request("path",suggestion ? qsTr("Save file as") : qsTr("Open local file"),kind,suggestion) }
        function onNativeDialog(title,folder,suggested) {
            chooser.title=title
            chooser.fileMode=suggested ? Native.FileDialog.SaveFile : Native.FileDialog.OpenFile
            chooser.currentFolder=folder.toString() ? folder : chooser.lastFolder
            chooser.selectedFile=suggested ? chooser.currentFolder.toString().replace(/\/?$/, "/")+encodeURIComponent(suggested) : ""
            chooser.open()
        }
        function onExitReady() { desk.closeOK=true; Qt.callLater(desk.close) }
    }
    Native.FileDialog {
        id: chooser
        property url lastFolder: Core.StandardPaths.writableLocation(Core.StandardPaths.HomeLocation)
        onAccepted: { lastFolder=currentFolder; backend.fileChosen(selectedFile) }
        onRejected: backend.fileChosen("")
    }
    Shortcut { sequences: [StandardKey.Open]; enabled: !prompt.visible; onActivated: backend.file("open") }
    Shortcut { sequences: [StandardKey.Save]; enabled: !prompt.visible; onActivated: backend.file("save") }
    Shortcut { sequences: [StandardKey.SaveAs]; enabled: !prompt.visible; onActivated: backend.file("bank") }
    Shortcut { sequences: [StandardKey.Undo]; enabled: !prompt.visible; onActivated: backend.run("undo") }
    Shortcut { sequences: [StandardKey.Redo]; enabled: !prompt.visible; onActivated: backend.run("redo") }
    Shortcut { sequence: "Ctrl+1"; onActivated: desk.openTab("Panel") }
    Shortcut { sequence: "Ctrl+2"; onActivated: desk.openTab("Edit") }
    Shortcut { sequence: "Ctrl+3"; onActivated: desk.openTab("Sequence") }
    Shortcut { sequence: "Ctrl+4"; onActivated: desk.openTab("Sample") }
    Shortcut { sequence: "F10"; enabled: !prompt.visible; onActivated: {
        if (!desk.panelMode) desk.openTab("Panel")
        desk.hardware=!desk.hardware
    } }
    Shortcut { sequence: "Ctrl+Meta+F"; enabled: Qt.platform.os === "osx"; onActivated: desk.visibility === Window.FullScreen ? desk.showNormal() : desk.showFullScreen() }
    Shortcut { sequence: "F11"; onActivated: desk.visibility === Window.FullScreen ? desk.showNormal() : desk.showFullScreen() }
    Item {
        id: focusBase
        anchors.fill: parent
        focus: true
        TapHandler { acceptedButtons: Qt.AllButtons; onTapped: if (desk.activeFocusItem && !(desk.activeFocusItem instanceof TextInput)) focusBase.forceActiveFocus() }
        ColumnLayout {
            anchors.fill: parent
            spacing: 0
            Rectangle {
                visible: !desk.hardware
                Layout.fillWidth: true; Layout.preferredHeight: 55
                color: "#1c2025"
                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 16; spacing: 6
                    Caption { text: "ASR–10"; font.italic: true; font.letterSpacing: -1; font.weight: Font.Black; color: "#d9e2e3"; font.pixelSize: 22; Layout.rightMargin: 7 }
                    KeyButton { text: s.bank + (backend.modified ? "  •" : ""); visible: desk.width>1010; size: 11; tip: qsTr("Disk and bank manager"); onClicked: desk.openTab("Disk") }
                    KeyButton { text: qsTr("Open"); fileOp: "open"; tip: "Ctrl+O" }
                    KeyButton { text: qsTr("Save"); fileOp: "save"; tip: "Ctrl+S" }
                    KeyButton { text: "↶"; size: 20; enabled: s.undo || s.audition; op: "undo"; tip: qsTr("Undo · Ctrl+Z"); flatKey: true }
                    KeyButton { text: "↷"; size: 20; enabled: s.redo || s.audition; op: "redo"; tip: qsTr("Redo · Ctrl+Shift+Z"); flatKey: true }
                    Item { Layout.fillWidth: true }
                    KeyButton { text: "●"; size: 15; objectName: "record"; op: "record"; tint: "#ff826e"; lit: s.armed || s.recording; tip: qsTr("Arm recording · F7") }
                    KeyButton { text: "■"; size: 15; objectName: "stop"; op: "stop"; tip: qsTr("Stop and rewind · Shift+F6") }
                    KeyButton { text: s.playing ? "Ⅱ" : "▶"; size: 15; objectName: "play"; op: "play"; tint: "#8ce1a7"; lit: s.playing; tip: qsTr("Play / pause · F5 from start") }
                    Rectangle {
                        implicitWidth: desk.width>1140?225:139; implicitHeight: 32; color: "#10171b"; border.color: "#333f46"; radius: 4
                        RowLayout {
                            anchors.fill: parent; anchors.margins: 8
                            Caption { visible: desk.width>1140; text: s.song ? s.songName : s.sequences[s.current] ?? ""; color: "#b3c9ce"; font.pixelSize: 10; Layout.preferredWidth: 81 }
                            Caption {
                                readonly property int pos: s.playing ? meters.tick : s.cursor
                                text: String(Math.floor(pos/s.barTicks)+1).padStart(3,"0")+"."+(Math.floor(Math.max(0,pos)%s.barTicks/s.beatTicks)+1)+"."+String(Math.max(0,pos)%s.beatTicks).padStart(2,"0")
                                font.family: "monospace"; font.pixelSize: 13; color: "#86edef"; Layout.fillWidth: true
                            }
                            Caption { text: "♩ "+s.tempo; color: "#c7dcde"; font.pixelSize: 12 }
                        }
                        TapHandler { onTapped: desk.openTab("Sequence") }
                    }
                    KeyButton { text: "↻"; size: 18; lit: !!s.loop; onClicked: backend.setValue(19,!s.loop); tip: qsTr("Loop playback") }
                    Item { Layout.fillWidth: true }
                    Column { visible: desk.width>935; spacing: 4; Layout.rightMargin: 7
                        Level { peak: meters.left }
                        Level { peak: meters.right }
                    }
                    Caption { text: s.live ? "AUDIO" : qsTr("SILENT"); color: s.live ? "#84d5b0" : "#f4b67f"; visible: desk.width>995; Layout.rightMargin: 5
                        TapHandler { onTapped: desk.openTab("I/O") }
                    }
                    KeyButton { text: qsTr("Panic"); tip: qsTr("All notes off · F12"); op: "panic" }
                }
            }
            Rectangle {
                visible: !desk.hardware
                Layout.fillWidth: true; Layout.preferredHeight: 39
                color: "#161a1f"
                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8; spacing: 0
                    Repeater {
                        model: desk.tabs
                        delegate: KeyButton {
                            required property string modelData
                            text: modelData; objectName: "tab_"+modelData
                            Layout.fillWidth: true; Layout.minimumWidth: 28; Layout.preferredWidth: modelData.length*6.8+18
                            size: desk.width<970?11:12
                            lit: desk.tab === modelData; flatKey: true
                            onClicked: desk.openTab(modelData)
                        }
                    }
                    Item { Layout.fillWidth: true; Layout.preferredWidth: Math.max(0,desk.width-1220) }
                    KeyButton { text: qsTr("Keys"); visible: !desk.panelMode && desk.width>955; lit: desk.showKeys; onClicked: desk.showKeys=!desk.showKeys }
                    KeyButton { text: qsTr("Hardware"); visible: desk.panelMode && desk.width>1110; tip: qsTr("Hide the software controls · F10 to switch back"); onClicked: desk.hardware=true }
                    KeyButton { text: qsTr("Labels"); visible: desk.width>1010; lit: desk.showLabels; onClicked: desk.showLabels=!desk.showLabels }
                    KeyButton { text: desk.zoom>1?"100%":"150%"; visible: desk.panelMode && desk.width>890; lit: desk.zoom>1; onClicked: desk.zoom=desk.zoom>1?1:1.5; tip: qsTr("Magnify the panel · scroll to pan") }
                }
            }
            Rectangle {
                visible: s.audition
                Layout.fillWidth: true; Layout.preferredHeight: 42; color: "#322d25"
                Row {
                    spacing: 8; anchors.centerIn: parent
                    Caption { text: s.original ? qsTr("ORIGINAL") : qsTr("NEW TAKE"); color: "#f4ca8a"; height: 30; width: 86 }
                    KeyButton { text: qsTr("Compare"); op: "compare" }
                    KeyButton { text: qsTr("Discard take"); op: "take" }
                    KeyButton { text: qsTr("Keep take"); op: "take"; arg: 1; lit: true }
                }
            }
            Loader {
                id: workspace
                visible: !desk.panelMode; active: visible
                Layout.fillWidth: true; Layout.fillHeight: true
                source: desk.panelMode ? "" : ["Edit","Commands","Effects","Layers"].includes(desk.tab) ? "SoundPage.qml" :
                        ["Song","Sequence","Mixer"].includes(desk.tab) ? "MusicPage.qml" :
                        ["Sample","Audio"].includes(desk.tab) ? "SamplePage.qml" : "SystemPage.qml"
            }
            Rectangle {
                id: wood
                Layout.fillWidth: true; Layout.fillHeight: desk.panelMode
                Layout.preferredHeight: desk.panelMode ? 320 : Math.min(desk.height*0.24,desk.width*0.176)
                visible: desk.panelMode || (desk.showKeys && desk.height>=700)
                gradient: Gradient { GradientStop { position:0; color:"#101317" } GradientStop { position:0.55; color:"#242a30" } GradientStop { position:1; color:"#101216" } }
                Flickable {
                    id: stage
                    anchors.fill: parent; clip: true; interactive: desk.panelMode && !desk.hardware && desk.zoom>1
                    boundsBehavior: Flickable.StopAtBounds
                    onInteractiveChanged: if (!interactive) { contentX=0; contentY=0 }
                    contentWidth: Math.max(width,instrument.width+12); contentHeight: desk.panelMode ? Math.max(height,instrument.height+8) : height
                    ScrollBar.horizontal: ScrollBar { policy: stage.interactive?ScrollBar.AsNeeded:ScrollBar.AlwaysOff }
                    ScrollBar.vertical: ScrollBar { policy: stage.interactive?ScrollBar.AsNeeded:ScrollBar.AlwaysOff }
                    Panel {
                        id: instrument
                        objectName: "instrument"
                        host: backend; labels: desk.showLabels
                        width: Math.max(1, desk.panelMode ? Math.min(stage.width-20,(stage.height-8)*1840/700)*(desk.hardware?1:desk.zoom) : Math.min(stage.width-12,stage.height*1840/360))
                        height: width*700/1840
                        x: (stage.contentWidth-width)/2; y: desk.panelMode ? (stage.contentHeight-height)/2 : stage.height-height
                    }
                }
            }
            PerformanceBar { Layout.fillWidth: true; visible: desk.panelMode && !desk.hardware; Layout.preferredHeight: desk.height>=690?135:77 }
            Rectangle {
                visible: !desk.hardware
                Layout.preferredHeight: 29; Layout.fillWidth: true; color: "#111418"
                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 16; spacing: 14
                    Caption {
                        text: backend.message || instrument.hint || (s.job ? s.job+" …" : s.hints)
                        color: backend.message ? "#f3c683" : instrument.hint ? "#94e0e2" : "#a7b3bd"
                        Layout.fillWidth: true
                    }
                    Caption { text: meters.voices+" / "+s.voiceLimit+"  VOICES"; color: "#8acece" }
                    Caption { text: (s.rate/1000).toFixed(s.rate===44100?1:3)+" kHz   •   16 BIT" }
                    Caption { text: (s.bytes/1048576).toFixed(2)+" / "+s.capacity/1048576+" MB" }
                }
            }
        }
    }
    KeyButton {
        visible: desk.hardware; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 9
        text: qsTr("Studio  ·  F10"); opacity: hovered ? 1 : 0.33
        onClicked: desk.hardware=false
    }
    DropArea {
        anchors.fill: parent; enabled: !prompt.visible
        onDropped: drop => { if (drop.hasUrls && drop.urls.length) { backend.path("open",drop.urls[0]); drop.acceptProposedAction() } }
        Rectangle { anchors.fill: parent; visible: parent.containsDrag; color: "#50152123"; border.width: 4; border.color: "#90dada" }
    }
    Dialog {
        id: prompt
        objectName: "prompt"
        property string purpose: ""
        property string kind: ""
        anchors.centerIn: parent; width: Math.min(525,desk.width-38); modal: true; focus: true; padding: 20
        standardButtons: Dialog.Ok | Dialog.Cancel
        function request(what,titleText,target,initial) {
            purpose=what; kind=target; title=titleText; input.text=initial
            open()
        }
        contentItem: TextField {
            id: input
            objectName: "input"
            visible: prompt.purpose!=="confirm"; implicitHeight: visible?38:0
            maximumLength: prompt.purpose==="name"?12:4096
            placeholderText: prompt.purpose==="path"?qsTr("Absolute path or ~/Music/…"):qsTr("Name")
            onAccepted: prompt.accept()
        }
        header: Caption { text: prompt.title; leftPadding: 20; rightPadding: 20; topPadding: 19; bottomPadding: 5; wrapMode: Text.Wrap; font.pixelSize: 15; color:"#e5ebee" }
        onOpened: { backend.blockKeys(true); if (input.visible) {input.forceActiveFocus(); input.selectAll()} }
        onClosed: backend.blockKeys(false)
        onAccepted: {
            if (purpose==="name") backend.setName(kind,input.text)
            else if (purpose==="path") backend.filePath(kind,input.text)
            else backend.acceptQuestion(true)
        }
        onRejected: if (purpose==="confirm") backend.acceptQuestion(false)
    }
}
