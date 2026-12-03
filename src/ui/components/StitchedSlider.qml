pragma ComponentBehavior: Bound
import QtQuick
import "."

// Three-stop stitched slider. Each stop is a name in words, never a number.
Item {
    id: slider

    property var stops: []
    property int currentIndex: 1

    signal selected(int index)

    implicitWidth: 300
    implicitHeight: 46
    height: implicitHeight

    readonly property real margin: 30
    readonly property real usable: width - margin * 2

    Rectangle {
        id: stitch
        x: slider.margin
        y: slider.height / 2 - 1
        width: slider.usable
        height: 2
        color: Theme.paperEdge
    }

    Repeater {
        model: slider.stops

        delegate: Item {
            id: stopItem
            required property int index
            required property var modelData

            readonly property real cx: slider.margin
                + (slider.stops.length > 1 ? index * slider.usable / (slider.stops.length - 1) : 0)
            readonly property bool active: slider.currentIndex === index

            x: cx - width / 2
            y: 0
            width: 56
            height: slider.height

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                y: slider.height / 2 - height / 2
                width: stopItem.active ? 16 : 12
                height: width
                radius: width / 2
                color: stopItem.active ? Theme.pastureDeep : Theme.paper
                border.color: Theme.ink
                border.width: Theme.hairline

                Behavior on width {
                    NumberAnimation { duration: Theme.durationQuick }
                }
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.verticalCenter
                anchors.topMargin: 13
                text: stopItem.modelData
                font.family: Theme.fontBody
                font.pixelSize: Theme.smallSize
                color: stopItem.active ? Theme.ink : Theme.inkSoft
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: slider.selected(stopItem.index)
            }
        }
    }
}
