import QtQuick
import QtQuick.Controls

ScrollView {
    id: slate
    default property alias childrenOnSlate: column.data
    property alias space: column.spacing
    contentWidth: availableWidth
    contentHeight: column.implicitHeight+28
    clip: true
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    Column {
        id: column
        x: 16; y: 14
        width: Math.max(1,slate.availableWidth-32)
        spacing: 12
    }
}
