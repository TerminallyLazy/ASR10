import QtQuick
import QtQuick.Controls

Sheet {
    id: page
    readonly property bool disk: area==="Disk"
    readonly property bool io: area==="I/O"
    readonly property bool help: area==="Help"
    readonly property var writeTypes: ["bank","inst","seq","song","fx","global","midi","sample","bounce","main","aux1","aux2","aux3","efa","floppy","diskCopy"]
    readonly property var labels: ["Bank • Save as","Instrument","Sequence","Song + sequences","Effect","Global settings","MIDI","WaveSample","Stereo mix","Main only","Aux 1","Aux 2","Aux 3","EFA instrument","Floppy image","Folder instruments → IMG"]
    readonly property var sounds: backend.library
    readonly property int libraryChoice: s.libraryIndex
    readonly property int drumStart: 128
    readonly property int firstSound: s.mounted ? 0 : libraryChoice>=s.localStart ? s.localStart : libraryChoice>=drumStart ? drumStart : 0
    readonly property int lastSound: s.mounted || firstSound===s.localStart ? page.sounds.length : firstSound===drumStart ? s.localStart : drumStart
    property int macroNumber: 1
    property int preset: 0
    Flow {
        visible: page.disk; width: parent.width; spacing: 7
        Heading { text: page.s.bank }
        KeyButton { text: qsTr("Rename"); op: "rename"; arg: 0 }
        KeyButton { text: qsTr("New bank"); op: "empty" }
        KeyButton { text: qsTr("Studio bank"); op: "factory" }
        KeyButton { text: qsTr("Open / mount"); fileOp: "open"; lit: true }
        KeyButton { text: qsTr("Enter path"); fileOp: "path" }
        KeyButton { text: qsTr("Save"); fileOp: "save" }
        KeyButton { text: qsTr("Save as"); fileOp: "bank" }
        KeyButton { text: qsTr("Free blocks"); op: "FREE SYSTEM BLOCKS" }
    }
    Flow {
        visible: page.disk; width: parent.width; spacing: 7
        Heading { text: qsTr("WRITE  /") }
        Repeater {
            model: page.writeTypes
            delegate: KeyButton {
                required property int index
                required property string modelData
                text: page.labels[index]; fileOp: modelData; size: 11
                enabled: (index!==15 || page.s.mounted) && page.s.job===""
            }
        }
    }
    Flow {
        visible: page.disk; width: parent.width; spacing: 7
        Heading { text: qsTr("PERFORMANCE PRESET") }
        Pick { model: page.s.presets.map((p,i)=>(i+1)+"  /  "+p); currentIndex: page.preset; onActivated: n => page.preset=n }
        KeyButton { text: qsTr("Store"); op: "storePreset"; arg: page.preset }
        KeyButton { text: qsTr("Recall"); op: "preset"; arg: page.preset }
        Caption { height: 30; text: qsTr("Saves track priority, ranges, transpose, patches, programs, volume and mix.") }
    }
    Flow {
        visible: page.disk; width: parent.width; spacing: 7
        Heading { text: page.s.mounted?qsTr("DISK IMAGE"):qsTr("STUDIO LIBRARY") }
        KeyButton { visible: page.s.mounted; text: qsTr("Eject"); op: "eject" }
        Caption { text: qsTr("LOAD INTO"); height: 30 }
        Pick { model: page.s.tracks.map((p,i)=>(i+1)+"  /  "+(p || "—")); currentIndex: page.s.active; op: "target" }
        KeyButton { text: page.s.fileType===2 || page.s.fileType===8 ? qsTr("Open folder") : page.s.fileType===3 ? qsTr("Load selected") : qsTr("Load bank instruments"); op: "sound"; arg: page.libraryChoice; lit: true }
        KeyButton { text: qsTr("Rename instrument"); op: "rename"; arg: 1 }
        KeyButton { text: qsTr("Delete instrument"); op: "DELETE INSTRUMENT" }
    }
    Flow {
        visible: page.disk; width: parent.width; spacing: 7
        Heading { text: qsTr("MACRO") }
        Pick { model: page.s.macros.map((name,i)=>(i+1)+"  /  "+(name || "—")); currentIndex: page.macroNumber-1; onActivated: n => page.macroNumber=n+1 }
        KeyButton { text: qsTr("Assign selected"); op: "storeMacro"; arg: page.macroNumber }
        KeyButton { text: qsTr("Locate"); op: "macro"; arg: page.macroNumber }
        KeyButton { text: qsTr("Load macros"); fileOp: "open" }
        KeyButton { text: qsTr("Save macros"); fileOp: "macros" }
        Caption { height: 30; text: qsTr("Selected: ")+(page.sounds[page.libraryChoice] || "—") }
    }
    Flow {
        visible: page.disk && page.s.mounted; width: parent.width; spacing: 7
        KeyButton { text: qsTr("Root"); op: "root"; enabled: page.s.inFolder }
        KeyButton { text: qsTr("Up"); op: "parent"; enabled: page.s.inFolder }
        Caption { text: page.s.directory; width: Math.min(page.width*0.36,implicitWidth); elide: Text.ElideLeft; height: 30 }
        Caption { text: page.s.fileBlocks+qsTr(" blocks"); height: 30; visible: page.s.fileType!==8 }
        Adjust { id: dial; from: 1000; to: 9999; value: 1201; textFromValue: n => String(n) }
        KeyButton { text: qsTr("Direct macro"); op: "directMacro"; arg: dial.value; tip: qsTr("Directory, subdirectory and two-digit instrument number; x000 enters directory x.") }
    }
    Flow {
        visible: page.disk && !page.s.mounted; width: parent.width; spacing: 7
        Heading { text: qsTr("SOUNDS") }
        KeyButton { text: qsTr("Studio")+" · "+page.drumStart; op: "browse"; arg: 0; lit: page.firstSound===arg }
        KeyButton { objectName: "drumSounds"; text: qsTr("808 / 909 / LinnDrum"); op: "browse"; arg: page.drumStart; lit: page.firstSound===arg }
        KeyButton {
            objectName: "localSounds"; text: qsTr("ASR-10 / Local")+" · "+Math.max(0,page.sounds.length-page.s.localStart)
            op: "browse"; arg: page.s.localStart; enabled: page.sounds.length>arg; lit: page.firstSound===arg
        }
        Caption {
            height: 30
            text: page.firstSound===page.drumStart ? qsTr("Kits: A kick · S snare · E clap · T closed hat · U open hat")
                : page.sounds.length<=page.s.localStart ? qsTr("Place .efa, .efe or .asri files in Music/ASR10 Sounds, then restart.")
                : qsTr("Double-click a sound to load it into the selected track.")
        }
    }
    Grid {
        visible: page.disk; width: parent.width; spacing: 5; columns: Math.max(1,Math.floor(width/182))
        Repeater {
            model: page.disk ? Math.max(0,page.lastSound-page.firstSound) : 0
            delegate: KeyButton {
                required property int index
                readonly property int number: page.firstSound+index
                objectName: "librarySound"+number
                text: (page.s.mounted ? "" : String(number+1).padStart(3,"0")+"     ")+(page.sounds[number] || "")
                width: (parent.width-(parent.columns-1)*parent.spacing)/parent.columns
                lit: page.libraryChoice===number
                onClicked: backend.run("browse",number)
                onDoubleClicked: backend.run("sound",number)
            }
        }
    }
    Flow {
        visible: page.io; width: parent.width; spacing: 8
        Heading { text: qsTr("AUDIO") }
        Caption { text: qsTr("OUTPUT"); height: 30 }
        Pick { width: Math.min(356,page.width*0.28); model: page.s.audioOutputs; currentIndex: page.s.outDevice; op: "outDevice" }
        Caption { text: qsTr("INPUT"); height: 30 }
        Pick { width: Math.min(356,page.width*0.28); model: page.s.audioInputs; currentIndex: page.s.inDevice; op: "inDevice" }
        KeyButton { text: qsTr("Rescan"); op: "devices" }
        KeyButton { text: qsTr("Restart audio"); op: "outDevice"; arg: page.s.outDevice }
    }
    Flow {
        visible: page.io; width: parent.width; spacing: 8
        Heading { text: qsTr("MIDI") }
        Caption { text: qsTr("OUTPUT"); height: 30 }
        Pick { width: Math.min(356,page.width*0.28); model: page.s.midiOutputs; currentIndex: page.s.midiOut; op: "midiOut" }
        Caption { text: qsTr("INPUT"); height: 30 }
        Pick { width: Math.min(356,page.width*0.28); model: page.s.midiInputs; currentIndex: page.s.midiIn; op: "midiIn" }
        KeyButton { text: qsTr("Send program"); op: "sendMidi" }
        KeyButton { text: qsTr("Import MIDI"); fileOp: "open" }
        KeyButton { text: qsTr("Export"); fileOp: "midi" }
    }
    Flow {
        visible: page.io; width: parent.width; spacing: 8
        Heading { text: "SYS-EX   /   "+page.s.sysexSize+" B" }
        KeyButton { text: page.s.sysexArm?qsTr("Stop capture"):qsTr("Receive"); op: "sysExArm"; tint: "#ff8676"; lit: page.s.sysexArm }
        KeyButton { text: qsTr("Open .syx"); fileOp: "open" }
        KeyButton { text: qsTr("Save .syx"); fileOp: "sysex"; enabled: page.s.sysexSize>0 }
        KeyButton { text: qsTr("Transmit"); op: "sysExSend"; enabled: !page.s.sysexArm && page.s.sysexSize>0 }
        KeyButton { text: qsTr("System"); lit: page.s.page===2; onClicked: backend.choosePage(2) }
        KeyButton { text: qsTr("Instrument"); lit: page.s.page===0; onClicked: backend.choosePage(0) }
        KeyButton { text: qsTr("Clock"); lit: page.s.page===1; onClicked: backend.choosePage(1) }
    }
    Params { visible: page.io }
    Flow {
        visible: page.help; width: parent.width; spacing: 10
        Heading { text: qsTr("ASR–10   /   QUICK START") }
        KeyButton { text: qsTr("Open owner's manual"); fileOp: "manual"; lit: true }
        KeyButton { text: qsTr("Add rhythm sequence"); op: "demo" }
        KeyButton { text: qsTr("Show key labels"); lit: desk.showLabels; onClicked: desk.showLabels=!desk.showLabels }
    }
    Grid {
        visible: page.help; width: parent.width; spacing: 12; columns: width>1170?3:2
        Repeater {
            model: [
                [qsTr("PLAY"),qsTr("Click a key near its tip for more velocity. A W S E D F T G Y H U J K O L P ; plays from C4. C V B N M , . / starts at C3. Z / X shifts octave, Shift strikes hard, Space holds the pedal. [ and ] are patch selects.")],
                [qsTr("PERFORM"),qsTr("Press 1–8 in Load mode for a track; Click again to deselect, double-click or Shift-click to stack. ↑ ↓ adjusts volume. Load + a track recalls a preset; Command + a track stores one. Use Disk to browse the studio sounds, drum machines and local instruments.")],
                [qsTr("PANEL"),qsTr("Edit or Command → page → arrows. Left and right find a field; up and down or Data Entry change it. Return confirms or sounds Enter Plays Key (C4 by default). F9 is the left footswitch. Esc cancels. Click the blue display for the extended editor. Ctrl+1 returns here.")],
                [qsTr("LOOP POINTS"),qsTr("Edit → Wave: use Enter on a sample or loop pointer to copy its address, then Esc on another to paste. Auto Loop Find snaps to matching zero crossings on mono layers. LoopPos slides the loop intact. Transwav jumps by whole loops.")],
                [qsTr("MAKE A SOUND"),qsTr("Drop an audio file to replace the active instrument. Add file loads a new WaveSample at the selected key. Set range and root in Pitch. Assign layers to patch and key-up combinations. Drag an envelope graph; hold Shift for the soft curve.")],
                [qsTr("SAMPLE"),qsTr("Choose an input in I/O, then Sample → Source setup. Set threshold and time. For internal sampling choose Main out. Start Sample, play, end capture and strike the root key. Destination Instrument replaces the slot. Monitor only through headphones.")],
                [qsTr("SEQUENCE"),qsTr("F7 arms record, F5 plays from the top. F6 stops or continues, Shift+F6 rewinds. Compare takes with ← → and accept with Return. Or turn on Step input and play a chord. Drag notes directly in Sequence, Shift for fine positioning.")],
                [qsTr("ARRANGE"),qsTr("Song builds a chain of sequences with repeats and per-step mutes. Turn on Song mode to hear it and record overlay tracks. Audio A / B capture or import clips. Use Disk → Stereo mix or export the separate main and aux pairs.")],
                [qsTr("SAVE"),qsTr("Ctrl+S saves a complete .asrbank, including samples, effects and songs. Ctrl+Shift+S saves a copy. Ctrl+O opens files; Ctrl+Z undoes an edit. Disk images and EFA interchange are experimental. Keep your original media backed up.")],
                [qsTr("SOUND LIBRARY"),qsTr("Disk → 808 / 909 / LinnDrum loads sampled kits and a chromatic 808 bass. The ASR-10 shipped with 30 instruments on eight floppies. Use Open / mount for your own disks, or place instrument files in Music/ASR10 Sounds and restart.")],
                [qsTr("DRUM CREDITS"),qsTr("TR-909 JGB: Janne G:son Berg / altemark, freesound.org/people/altemark/packs/1643/ · CC BY 4.0 (creativecommons.org/licenses/by/4.0/). Hits converted and mapped. Crash: 3nderium, CC0. TR-808: Michael Fischer, CC0. LinnDrum: Oramics, public domain.")],
                [qsTr("DEVICES"),qsTr("I/O selects audio and MIDI ports. F12 silences stuck voices. F10 toggles hardware view, F11 full screen. Ctrl+2 opens Edit, Ctrl+3 Sequence, Ctrl+4 Sample. This independent software instrument models the panel and sound; it does not run Ensoniq firmware.")]
            ]
            delegate: Rectangle {
                required property var modelData
                width: (parent.width-(parent.columns-1)*parent.spacing)/parent.columns; height: 148
                color: "#20262b"; radius: 6
                Heading { text: modelData[0]; x: 15; y: 6 }
                Caption { id: body; x: 15; y: 38; width: parent.width-30; text: Qt.platform.os==="osx" ? modelData[1].replace(/Ctrl\+/g,"⌘+") : modelData[1]; wrapMode: Text.Wrap; font.pixelSize: 13; font.weight: Font.Normal; color: "#c6cfd4"; lineHeight: 1.25 }
            }
        }
    }
}
