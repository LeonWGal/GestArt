import QtQuick
import QtQuick.Controls
import "GalTheme.js" as Gal

AbstractButton {
    id: control
    required property string title
    required property url iconSource
    required property color ink
    required property color selectedFill
    required property color focusInk
    property bool compact: false
    implicitHeight: 56
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: title
    ToolTip.visible: compact && (hovered || visualFocus)
    ToolTip.text: title
    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: Rectangle {
        radius: 8
        color: control.down || control.hovered ? Qt.rgba(control.ink.r, control.ink.g, control.ink.b, .06) : "transparent"
        border.width: control.visualFocus ? 2 : 0
        border.color: control.focusInk
    }
    contentItem: Item {
        Row {
            anchors.centerIn: parent
            spacing: 10
            Rectangle {
                width: 32
                height: 32
                radius: 8
                color: control.selectedFill
                Image {
                    anchors.centerIn: parent
                    width: 18
                    height: 18
                    source: control.iconSource
                    sourceSize: Qt.size(36, 36)
                }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: !control.compact
                text: control.title
                color: control.ink
                font.family: Gal.interfaceFont()
                font.pixelSize: Gal.typography.brand
                font.weight: Font.DemiBold
            }
        }
    }
}
