import QtQuick
import "."

// A read-only, plain-text view of the Kiro handoff. The text is shown as it
// is: never rendered as rich text, never linked, never run.
Item {
    id: view

    property string text: ""
    property int maxHeight: 220
    readonly property bool hasText: view.text.length > 0

    implicitHeight: view.hasText ? Math.min(view.maxHeight, body.contentHeight + 16) : empty.implicitHeight + 16
    height: implicitHeight

    Rectangle {
        anchors.fill: parent
        radius: 8
        color: Theme.paper
        border.color: Theme.paperEdge
        border.width: Theme.hairline
    }

    Flickable {
        id: flick
        anchors.fill: parent
        anchors.margins: 8
        visible: view.hasText
        clip: true
        contentWidth: width
        contentHeight: body.contentHeight
        boundsBehavior: Flickable.StopAtBounds

        TextEdit {
            id: body
            width: flick.width
            text: view.text
            textFormat: TextEdit.PlainText
            readOnly: true
            selectByMouse: true
            wrapMode: TextEdit.Wrap
            font.family: "Consolas"
            font.pixelSize: 11
            color: Theme.ink
            Accessible.name: "Kiro handoff preview"
        }
    }

    Text {
        id: empty
        anchors.centerIn: parent
        visible: !view.hasText
        text: "No handoff to show yet."
        font.family: Theme.fontBody
        font.pixelSize: 12
        color: Theme.inkSoft
    }
}
