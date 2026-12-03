pragma ComponentBehavior: Bound
import QtQuick
import "."

Item {
    id: menu
    width: 178
    height: 226

    property bool opened: false
    property var actions: [
        { key: "open", label: "Open Shepard", glyph: "open" },
        { key: "help", label: "Let me help", glyph: "help" },
        { key: "activity", label: "Activity", glyph: "activity" },
        { key: "settings", label: "Settings", glyph: "settings" },
        { key: "nap", label: "Take a nap", glyph: "nap" },
        { key: "exit", label: "Exit", glyph: "exit" }
    ]

    signal actionTriggered(string action)
    signal petalHovered(string action)

    Column {
        anchors.centerIn: parent
        spacing: 4

        Repeater {
            model: menu.actions

            delegate: Item {
                id: row
                required property int index
                required property var modelData

                width: menu.width
                height: 34

                readonly property bool hovered: pointer.containsMouse

                scale: menu.opened ? 1 : 0.88
                opacity: menu.opened ? 1 : 0

                Behavior on scale {
                    NumberAnimation {
                        duration: 170 + row.index * 22
                        easing.type: Easing.OutBack
                    }
                }

                Behavior on opacity {
                    NumberAnimation {
                        duration: 140 + row.index * 22
                        easing.type: Easing.OutQuad
                    }
                }

                Rectangle {
                    anchors.fill: parent
                    radius: 17
                    color: Theme.paper
                    border.color: Theme.ink
                    border.width: 1.3
                    rotation: row.index % 2 === 0 ? -0.5 : 0.5
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 1.4
                    radius: 16
                    color: row.hovered ? "#28EFC94C" : "transparent"
                }

                MenuGlyph {
                    x: 10
                    anchors.verticalCenter: parent.verticalCenter
                    kind: row.modelData.glyph
                }

                Text {
                    x: 38
                    width: parent.width - 48
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.modelData.label
                    font.family: Theme.fontBody
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    color: Theme.ink
                    elide: Text.ElideRight
                }

                MouseArea {
                    id: pointer
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: menu.actionTriggered(row.modelData.key)
                    onContainsMouseChanged: {
                        if (containsMouse) {
                            menu.petalHovered(row.modelData.key)
                        }
                    }
                }
            }
        }
    }
}
