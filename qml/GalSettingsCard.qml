import QtQuick
import QtQuick.Layouts
import "GalTheme.js" as Gal

Rectangle {
    id: card
    default property alias rows: content.data
    required property color surface
    required property color rim
    required property color ink
    property string title: ""
    property int inset: 20
    property alias spacing: content.spacing
    implicitHeight: content.implicitHeight + 2 * inset
    color: surface
    radius: 12
    border.color: rim

    property ColumnLayout layout: ColumnLayout {
        id: content
        parent: card
        anchors.fill: parent
        anchors.margins: card.inset
        spacing: 12
        Text {
            visible: card.title !== ""
            text: card.title
            color: card.ink
            font.family: Gal.interfaceFont()
            font.pixelSize: Gal.typography.section
            font.weight: Font.DemiBold
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
    }
}
