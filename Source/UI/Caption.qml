import QtQuick

Text {
    color: "#9da9b0"
    font.pixelSize: 11
    font.weight: Font.DemiBold
    verticalAlignment: Text.AlignVCenter
    elide: wrapMode === Text.NoWrap ? Text.ElideRight : Text.ElideNone
}
