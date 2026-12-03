pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import "."

Item {
    id: glyph
    width: 20
    height: 20

    property string kind: "open"
    property color ink: Theme.ink

    Rectangle {
        visible: glyph.kind === "open"
        x: 3
        y: 6
        width: 14
        height: 10
        radius: 2
        color: "transparent"
        border.color: glyph.ink
        border.width: 1.4
    }

    Rectangle {
        visible: glyph.kind === "open"
        x: 7
        y: 3
        width: 6
        height: 2
        radius: 1
        color: glyph.ink
    }

    Rectangle {
        visible: glyph.kind === "open"
        x: 9
        y: 10
        width: 2
        height: 4
        radius: 1
        color: glyph.ink
    }

    Rectangle {
        visible: glyph.kind === "open"
        x: 5
        y: 9
        width: 2
        height: 2
        radius: 1
        color: glyph.ink
    }

    Rectangle {
        visible: glyph.kind === "open"
        x: 13
        y: 9
        width: 2
        height: 2
        radius: 1
        color: glyph.ink
    }

    Repeater {
        model: 3

        Rectangle {
            required property int index

            visible: glyph.kind === "activity"
            x: 3
            y: 5 + index * 4
            width: 14 - index * 3
            height: 1.6
            radius: 0.8
            color: glyph.ink
        }
    }

    Rectangle {
        visible: glyph.kind === "activity"
        x: 3
        y: 15
        width: 2
        height: 2
        radius: 1
        color: Theme.pastureDeep
    }

    Repeater {
        model: 3

        Item {
            id: settingsRow
            required property int index

            visible: glyph.kind === "settings"
            x: 3
            y: 3 + index * 5
            width: 14
            height: 4

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 14
                height: 1.4
                radius: 0.7
                color: glyph.ink
            }

            Rectangle {
                x: settingsRow.index === 0 ? 3 : settingsRow.index === 1 ? 9 : 6
                anchors.verticalCenter: parent.verticalCenter
                width: 4
                height: 4
                radius: 2
                color: Theme.paper
                border.color: glyph.ink
                border.width: 1.2
            }
        }
    }

    Rectangle {
        visible: glyph.kind === "pause"
        x: 6
        y: 4
        width: 3
        height: 12
        radius: 1.5
        color: glyph.ink
    }

    Rectangle {
        visible: glyph.kind === "pause"
        x: 11
        y: 4
        width: 3
        height: 12
        radius: 1.5
        color: glyph.ink
    }

    Shape {
        visible: glyph.kind === "play"
        width: 20
        height: 20
        antialiasing: true

        ShapePath {
            fillColor: glyph.ink
            strokeColor: "transparent"
            startX: 7
            startY: 4
            PathLine { x: 16; y: 10 }
            PathLine { x: 7; y: 16 }
            PathLine { x: 7; y: 4 }
        }
    }

    Rectangle {
        visible: glyph.kind === "exit"
        x: 3
        y: 3
        width: 10
        height: 14
        radius: 2
        color: "transparent"
        border.color: glyph.ink
        border.width: 1.4
    }

    Rectangle {
        visible: glyph.kind === "exit"
        x: 9
        y: 9.3
        width: 9
        height: 1.4
        radius: 0.7
        color: glyph.ink
    }

    Rectangle {
        visible: glyph.kind === "exit"
        x: 13
        y: 7.3
        width: 5
        height: 1.4
        radius: 0.7
        color: glyph.ink
        rotation: 45
        transformOrigin: Item.Left
    }

    Rectangle {
        visible: glyph.kind === "exit"
        x: 13
        y: 11.3
        width: 5
        height: 1.4
        radius: 0.7
        color: glyph.ink
        rotation: -45
        transformOrigin: Item.Left
    }

    Rectangle {
        visible: glyph.kind === "help"
        x: 2.5
        y: 3
        width: 15
        height: 11
        radius: 5
        color: "transparent"
        border.color: glyph.ink
        border.width: 1.4
    }

    Shape {
        visible: glyph.kind === "help"
        width: 20
        height: 20
        antialiasing: true

        ShapePath {
            fillColor: glyph.ink
            strokeColor: "transparent"
            startX: 6
            startY: 12
            PathLine { x: 6; y: 17 }
            PathLine { x: 10; y: 12 }
            PathLine { x: 6; y: 12 }
        }
    }

    Rectangle {
        visible: glyph.kind === "help"
        x: 6
        y: 6
        width: 2.4
        height: 2.4
        radius: 1.2
        color: glyph.ink
    }

    Rectangle {
        visible: glyph.kind === "help"
        x: 9
        y: 6
        width: 2.4
        height: 2.4
        radius: 1.2
        color: glyph.ink
    }

    Rectangle {
        visible: glyph.kind === "help"
        x: 12
        y: 6
        width: 2.4
        height: 2.4
        radius: 1.2
        color: glyph.ink
    }

    Text {
        visible: glyph.kind === "nap"
        x: 7
        y: 1
        text: "z"
        font.family: Theme.fontCharacter
        font.pixelSize: 13
        color: glyph.ink
    }

    Text {
        visible: glyph.kind === "nap"
        x: 3
        y: 8
        text: "z"
        font.family: Theme.fontCharacter
        font.pixelSize: 9
        color: glyph.ink
    }

    // ---- Notebook / Ledger icons ----
    Rectangle {
        visible: glyph.kind === "heart"
        x: 3
        y: 5
        width: 8
        height: 8
        radius: 4
        color: glyph.ink
    }

    Rectangle {
        visible: glyph.kind === "heart"
        x: 9
        y: 5
        width: 8
        height: 8
        radius: 4
        color: glyph.ink
    }

    Rectangle {
        visible: glyph.kind === "heart"
        x: 5
        y: 8
        width: 10
        height: 10
        rotation: 45
        color: glyph.ink
    }

    Rectangle {
        visible: glyph.kind === "folder"
        x: 2
        y: 4
        width: 7
        height: 3
        radius: 1
        color: glyph.ink
    }

    Rectangle {
        visible: glyph.kind === "folder"
        x: 2
        y: 6
        width: 16
        height: 10
        radius: 2
        color: "transparent"
        border.color: glyph.ink
        border.width: 1.4
    }

    Rectangle {
        visible: glyph.kind === "bell"
        x: 4
        y: 5
        width: 12
        height: 8
        radius: 6
        color: "transparent"
        border.color: glyph.ink
        border.width: 1.4
    }

    Rectangle {
        visible: glyph.kind === "bell"
        x: 2
        y: 12
        width: 16
        height: 2
        radius: 1
        color: glyph.ink
    }

    Rectangle {
        visible: glyph.kind === "bell"
        x: 9
        y: 15
        width: 2
        height: 2
        radius: 1
        color: glyph.ink
    }

    Rectangle {
        visible: glyph.kind === "note"
        x: 4
        y: 2
        width: 12
        height: 16
        radius: 2
        color: "transparent"
        border.color: glyph.ink
        border.width: 1.4
    }

    Repeater {
        model: 3

        Rectangle {
            required property int index

            visible: glyph.kind === "note"
            x: 7
            y: 6 + index * 4
            width: 6
            height: 1.4
            radius: 0.7
            color: glyph.ink
        }
    }

    Rectangle {
        visible: glyph.kind === "info"
        x: 2
        y: 2
        width: 16
        height: 16
        radius: 8
        color: "transparent"
        border.color: glyph.ink
        border.width: 1.4
    }

    Rectangle {
        visible: glyph.kind === "info"
        x: 9
        y: 5
        width: 2
        height: 2
        radius: 1
        color: glyph.ink
    }

    Rectangle {
        visible: glyph.kind === "info"
        x: 9
        y: 9
        width: 2
        height: 6
        radius: 1
        color: glyph.ink
    }

    Rectangle {
        visible: glyph.kind === "ledger"
        x: 3
        y: 2
        width: 14
        height: 16
        radius: 2
        color: "transparent"
        border.color: glyph.ink
        border.width: 1.4
    }

    Repeater {
        model: 3

        Rectangle {
            required property int index

            visible: glyph.kind === "ledger"
            x: 6
            y: 6 + index * 4
            width: 9 - index * 2
            height: 1.4
            radius: 0.7
            color: glyph.ink
        }
    }
}
