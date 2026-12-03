pragma ComponentBehavior: Bound
import QtQuick
import "."

// Stitched paper tabs down the left edge of the Notebook.
// The active tab lifts toward the page and gains an ink outline.
Item {
    id: tabs

    property var model: []
    property int currentIndex: 0
    property int rowHeight: 46
    property int rowSpacing: 6

    signal selected(int index)

    implicitWidth: 176
    implicitHeight: column.height
    width: implicitWidth
    height: implicitHeight

    Column {
        id: column
        width: tabs.width
        spacing: tabs.rowSpacing

        Repeater {
            model: tabs.model

            delegate: Item {
                id: tabRow
                required property int index
                required property var modelData

                readonly property bool active: tabs.currentIndex === index
                readonly property bool hovered: pointer.containsMouse

                width: tabs.width
                height: tabs.rowHeight

                Rectangle {
                    id: tabCard
                    x: tabRow.active ? 8 : 0
                    width: tabRow.width - 8
                    height: tabRow.height
                    radius: 12
                    color: tabRow.active ? Theme.paper
                                        : tabRow.hovered ? Theme.fleece : "transparent"
                    border.color: tabRow.active ? Theme.ink : Theme.paperEdge
                    border.width: Theme.hairline

                    Behavior on x {
                        NumberAnimation { duration: Theme.durationQuick; easing.type: Easing.OutQuad }
                    }

                    Rectangle {
                        id: activeRule
                        visible: tabRow.active
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: 3
                        height: 20
                        radius: 1.5
                        color: Theme.pastureDeep
                    }

                    MenuGlyph {
                        x: 12
                        anchors.verticalCenter: parent.verticalCenter
                        kind: tabRow.modelData.icon
                    }

                    Text {
                        x: 40
                        anchors.verticalCenter: parent.verticalCenter
                        text: tabRow.modelData.label
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.smallSize + 1
                        font.weight: tabRow.active ? Font.DemiBold : Font.Normal
                        color: Theme.ink
                    }
                }

                MouseArea {
                    id: pointer
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: tabs.selected(tabRow.index)
                }
            }
        }
    }
}
