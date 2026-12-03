import QtQuick
import "."

// Stitched paper toggle switch.
Item {
    id: toggle

    property bool checked: false

    signal toggled(bool value)

    implicitWidth: 52
    implicitHeight: 28
    width: implicitWidth
    height: implicitHeight

    Rectangle {
        id: track
        anchors.fill: parent
        radius: height / 2
        color: toggle.checked ? Theme.pasture : Theme.fleeceShade
        border.color: Theme.ink
        border.width: Theme.hairline
    }

    Rectangle {
        id: knob
        width: height
        height: track.height - 6
        y: 3
        x: toggle.checked ? track.width - width - 3 : 3
        radius: height / 2
        color: Theme.paper
        border.color: Theme.ink
        border.width: 1.2

        Behavior on x {
            NumberAnimation { duration: Theme.durationQuick; easing.type: Easing.OutQuad }
        }
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: {
            toggle.checked = !toggle.checked
            toggle.toggled(toggle.checked)
        }
    }
}
