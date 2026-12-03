import QtQuick
import "."

// Paper chip button. One primary ("loud") fill at most per group.
Item {
    id: button

    property string text: ""
    property bool primary: false

    signal clicked()

    implicitWidth: label.implicitWidth + Theme.space6
    implicitHeight: 34
    width: implicitWidth
    height: implicitHeight
    opacity: enabled ? 1 : 0.45

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: button.primary ? Theme.pastureDeep : Theme.paper
        border.color: button.primary ? Theme.pastureDeep : Theme.ink
        border.width: Theme.hairline
    }

    Text {
        id: label
        anchors.centerIn: parent
        text: button.text
        font.family: Theme.fontBody
        font.pixelSize: Theme.smallSize + 1
        font.weight: Font.DemiBold
        color: button.primary ? Theme.fleece : Theme.ink
    }

    MouseArea {
        anchors.fill: parent
        enabled: button.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: button.clicked()
    }
}
