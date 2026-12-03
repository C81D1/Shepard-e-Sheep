pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import "."

// A small hand-drawn paper card the sheep "speaks" through.
// Dumb visual: the owning window controls text/kind/shown and lifetime.
//
// actions: optional buttons, [{ id, label, primary }], at most two are shown.
// A click emits actionClicked(id), but only while the bubble is shown, so a
// bubble that is fading out can never be answered. hovered lets the owner
// keep it up while the pointer is on it.
Item {
    id: bubble

    property string text: ""
    property string kind: "info"
    property bool shown: false
    property int maxWidth: 208
    property var actions: []
    readonly property var shownActions: (bubble.actions || []).slice(0, 2)
    readonly property bool hovered: bubbleHover.hovered
    signal actionClicked(string id)

    HoverHandler {
        id: bubbleHover
    }

    readonly property color accent: kind === "happy" ? Theme.pasture
                                  : kind === "curious" ? Theme.wheat
                                  : kind === "concerned" ? Theme.rose
                                  : Theme.slate

    width: card.width
    height: card.height + 12
    opacity: shown ? 1 : 0
    scale: shown ? 1 : 0.9
    visible: opacity > 0.02
    transformOrigin: Item.Bottom

    Behavior on opacity {
        NumberAnimation {
            duration: bubble.shown ? 210 : 150
            easing.type: bubble.shown ? Easing.OutQuad : Easing.InQuad
        }
    }

    Behavior on scale {
        NumberAnimation {
            duration: bubble.shown ? 240 : 140
            easing.type: bubble.shown ? Easing.OutBack : Easing.InQuad
        }
    }

    TextMetrics {
        id: metrics
        font.family: Theme.fontCharacter
        font.pixelSize: 15
        text: bubble.text
    }

    Rectangle {
        x: card.x + 2
        y: card.y + 3
        width: card.width
        height: card.height
        radius: card.radius
        color: Theme.shadow
        rotation: card.rotation
    }

    Shape {
        x: bubble.width / 2 - width / 2
        y: card.height - 3
        width: 22
        height: 15
        antialiasing: true

        ShapePath {
            strokeColor: Theme.ink
            strokeWidth: 1.6
            fillColor: Theme.paper
            startX: 2
            startY: 0
            PathLine { x: 11; y: 14 }
            PathLine { x: 20; y: 0 }
            PathLine { x: 2; y: 0 }
        }
    }

    Rectangle {
        id: card
        width: Math.min(bubble.maxWidth, Math.max(metrics.width + 42, buttons.visible ? buttons.width + 40 : 0))
        height: label.height + 20 + (buttons.visible ? buttons.height + 6 : 0)
        radius: 16
        color: Theme.paper
        border.color: Theme.ink
        border.width: 1.6
        rotation: -0.6

        Rectangle {
            id: dot
            x: 13
            y: buttons.visible ? 16 : (card.height - 8) / 2
            width: 8
            height: 8
            radius: 4
            color: bubble.accent
        }

        Text {
            id: label
            x: 27
            y: 10
            width: Math.max(40, card.width - 40)
            text: bubble.text
            color: Theme.ink
            font.family: Theme.fontCharacter
            font.pixelSize: 15
            wrapMode: Text.WordWrap
            lineHeight: 1.05
        }

        Row {
            id: buttons
            x: 27
            y: label.y + label.height + 6
            spacing: 6
            visible: bubble.shownActions.length > 0

            Repeater {
                model: bubble.shownActions
                delegate: PaperButton {
                    id: actionButton
                    required property var modelData
                    height: 26
                    text: actionButton.modelData.label
                    primary: !!actionButton.modelData.primary
                    enabled: bubble.shown
                    Accessible.name: actionButton.modelData.label
                    onClicked: if (bubble.shown) bubble.actionClicked(actionButton.modelData.id)
                }
            }
        }
    }
}
