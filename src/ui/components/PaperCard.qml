import QtQuick
import "."

// A paper slip used inside the Notebook and the Ledger.
// Optional heading; put the body in the `content` property.
Item {
    id: card

    property string heading: ""
    property alias content: inner.data

    implicitWidth: 260
    implicitHeight: inner.y + inner.height + Theme.space4
    height: implicitHeight

    Rectangle {
        anchors.fill: parent
        radius: 12
        color: Theme.paper
        border.color: Theme.paperEdge
        border.width: Theme.hairline
    }

    Text {
        id: headingText
        x: Theme.space4
        y: Theme.space4
        text: card.heading
        visible: text.length > 0
        font.family: Theme.fontBody
        font.pixelSize: Theme.smallSize + 1
        font.weight: Font.DemiBold
        color: Theme.ink
    }

    Item {
        id: inner
        x: Theme.space4
        y: headingText.visible ? headingText.y + headingText.height + Theme.space2 : Theme.space4
        width: card.width - Theme.space4 * 2
        height: childrenRect.height
    }
}
