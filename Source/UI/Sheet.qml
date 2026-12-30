import QtQuick

Slate {
    readonly property var s: backend.info
    readonly property var m: backend.meters
    readonly property string area: desk.tab
    property int lineHeight: 30
    function editPage(p) { backend.run("editor",p) }
    function open(area) { backend.showEditor(area) }
    function keyName(n) { return ["C","C♯","D","D♯","E","F","F♯","G","G♯","A","A♯","B"][n%12]+(Math.floor(n/12)-1) }
}
