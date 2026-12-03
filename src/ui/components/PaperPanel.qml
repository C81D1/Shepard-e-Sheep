import QtQuick
import QtQuick.Shapes
import "."

// Shared paper-panel shell for the Notebook and the Ledger.
//
// A warm flat card with an ink outline, a soft warm shadow, a character-face
// title, a body-face subtitle and a folded dog-ear close in the top-right
// corner. Page content goes in the `content` property and is laid out below
// the header rule, above the footer status line.
Item {
    id: panel

    property string title: ""
    property string subtitle: ""
    property string footer: ""
    property alias content: slot.data

    signal closeRequested()

    implicitWidth: 640
    implicitHeight: 520

    Rectangle {
        id: shadow
        anchors.fill: card
        anchors.topMargin: 6
        radius: Theme.radiusPanel
        color: Theme.shadow
    }

    Rectangle {
        id: card
        anchors.fill: parent
        radius: Theme.radiusPanel
        color: Theme.paper
        border.color: Theme.ink
        border.width: Theme.hairline

        Text {
            id: titleText
            x: Theme.space6
            y: Theme.space6 - 4
            text: panel.title
            visible: text.length > 0
            font.family: Theme.fontCharacter
            font.pixelSize: Theme.displaySize
            color: Theme.ink
        }

        Text {
            id: subtitleText
            x: Theme.space6
            y: titleText.visible ? titleText.y + titleText.height + 1 : Theme.space6
            width: card.width - Theme.space6 * 2 - 44
            text: panel.subtitle
            visible: text.length > 0
            wrapMode: Text.WordWrap
            font.family: Theme.fontBody
            font.pixelSize: Theme.smallSize + 1
            color: Theme.inkSoft
        }

        Rectangle {
            id: rule
            x: Theme.space6
            y: subtitleText.visible ? subtitleText.y + subtitleText.height + Theme.space3
                                    : titleText.y + titleText.height + Theme.space3
            width: card.width - Theme.space6 * 2
            height: 1
            color: Theme.paperEdge
        }

        Item {
            id: slot
            x: 0
            y: rule.y + rule.height + Theme.space4
            width: card.width
            height: card.height - y - (footerText.visible ? footerText.height + Theme.space4 : Theme.space4)
        }

        Text {
            id: footerText
            x: Theme.space6
            y: card.height - height - Theme.space3
            text: panel.footer
            visible: text.length > 0
            font.family: Theme.fontBody
            font.pixelSize: Theme.smallSize
            color: Theme.inkSoft
        }

        Item {
            id: dogEar
            x: card.width - width - 4
            y: 4
            width: 34
            height: 34

            Shape {
                anchors.fill: parent
                antialiasing: true

                ShapePath {
                    strokeColor: Theme.ink
                    strokeWidth: Theme.hairline
                    fillColor: Theme.fleeceShade
                    startX: 8
                    startY: 0
                    PathLine { x: 34; y: 0 }
                    PathLine { x: 34; y: 26 }
                    PathLine { x: 8; y: 0 }
                }
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: panel.closeRequested()
            }
        }
    }
}
