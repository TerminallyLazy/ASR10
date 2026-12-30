import QtQuick

Rectangle {
    id: gauge
    property real peak: 0
    property bool upright: false
    readonly property real amount: Math.max(0, Math.min(1, Math.log(peak * 100 + 1) / Math.log(101)))
    color: "#0d1114"
    radius: 1
    implicitWidth: upright ? 6 : 100
    implicitHeight: upright ? 100 : 4
    Rectangle {
        anchors.left: parent.left; anchors.bottom: parent.bottom
        width: gauge.upright ? parent.width : parent.width*gauge.amount
        height: gauge.upright ? parent.height*gauge.amount : parent.height
        color: gauge.peak >= 0.99 ? "#fc7667" : gauge.peak > 0.78 ? "#ffd28c" : "#77d8b5"
        radius: 1
    }
}
