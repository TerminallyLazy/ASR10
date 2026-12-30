import QtQuick
import QtQuick.Controls

Grid {
    id: list
    property var entries: backend.fields
    property int selected: backend.info.field
    property int rowWidth: 300
    width: parent.width
    columns: Math.max(1, Math.floor((width+8)/(rowWidth+8)))
    spacing: 7
    Repeater {
        model: list.entries.length
        delegate: Rectangle {
            id: cell
            required property int index
            readonly property var item: list.entries[index] ?? ({label:"",id:-1,value:0,low:0,high:0,text:"",choices:[]})
            readonly property bool choice: item.choices.length > 0
            readonly property bool active: list.selected === index
            width: Math.max(1,(list.width-(list.columns-1)*list.spacing)/list.columns)
            height: 53
            color: active ? "#213337" : "#22272c"
            radius: 5
            border.color: active ? "#477277" : "#30363b"
            Caption {
                x: 10; y: cell.choice?16:6; height: 18
                width: Math.max(0,(cell.choice?menu.x:adjust.x)-16)
                font.pixelSize: 11; minimumPixelSize: 9; fontSizeMode: Text.HorizontalFit
                color: cell.active ? "#9fe6e6" : "#bbc4ca"
                text: cell.item.label + (!cell.choice && String(cell.item.value)!==cell.item.text ? "    " + cell.item.text : "")
            }
            Pick {
                id: menu
                visible: cell.choice
                x: parent.width-width-9; anchors.verticalCenter: parent.verticalCenter
                width: Math.min(parent.width*0.56,205)
                model: cell.item.choices; currentIndex: cell.item.value-cell.item.low
                param: cell.item.id; offset: cell.item.low
            }
            Slider {
                id: slider
                visible: !cell.choice
                x: 7; y: 22; height: 25; width: Math.max(1,adjust.x-14)
                from: cell.item.low; to: Math.max(from,cell.item.high); value: cell.item.value
                stepSize: 1; focusPolicy: Qt.NoFocus
                onMoved: backend.setValue(cell.item.id,Math.round(value))
            }
            Adjust {
                id: adjust
                visible: !cell.choice
                x: parent.width-width-9; anchors.verticalCenter: parent.verticalCenter
                from: cell.item.low; to: Math.max(from,cell.item.high)
                value: cell.item.value; param: cell.item.id
            }
        }
    }
}
