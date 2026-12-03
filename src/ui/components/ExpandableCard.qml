import QtQuick
import "."

// A paper slip that opens and closes. Click the header, or focus it (Tab) and
// press Space or Enter. Put the body in `content`, like PaperCard.
//
//   ExpandableCard {
//       title: "Ready to tidy"; subtitle: "3 groups"
//       calm: app.settingValue("calm_motion", false)
//       content: Column { width: parent.width; ... }
//   }
//
// calm: open and close instantly (the "calm motion" setting).
// framed: false gives a lighter row for use inside another card.
FocusScope {
    id: card

    property string title: ""
    property string subtitle: ""
    property bool expanded: false
    property bool calm: false
    property bool framed: true
    property alias content: inner.data
    signal toggled(bool expanded)

    function toggle() {
        card.expanded = !card.expanded
        card.toggled(card.expanded)
    }

    readonly property real pad: card.framed ? Theme.space4 : Theme.space1

    implicitWidth: 260
    implicitHeight: header.height + body.height + (card.framed ? Theme.space2 : 0)
    height: implicitHeight
    activeFocusOnTab: true

    Accessible.role: Accessible.Button
    Accessible.name: card.title
    Accessible.description: (card.subtitle.length > 0 ? card.subtitle + ". " : "")
                            + (card.expanded ? "Expanded" : "Collapsed")
    Accessible.onPressAction: card.toggle()

    Keys.onSpacePressed: card.toggle()
    Keys.onReturnPressed: card.toggle()
    Keys.onEnterPressed: card.toggle()

    Rectangle {
        anchors.fill: parent
        visible: card.framed
        radius: 12
        color: Theme.paper
        border.color: card.activeFocus ? Theme.ink : Theme.paperEdge
        border.width: Theme.hairline
    }

    Rectangle {
        anchors.fill: header
        visible: !card.framed && (headerMouse.containsMouse || card.activeFocus)
        radius: 6
        color: Theme.fleeceShade
        opacity: 0.5
    }

    Item {
        id: header
        x: 0
        y: 0
        width: card.width
        height: Math.max(titleText.height + (subtitleText.visible ? subtitleText.height + 2 : 0), 18) + card.pad * 2

        Text {
            id: chevron
            x: card.pad
            anchors.verticalCenter: parent.verticalCenter
            text: "\u25B8"
            rotation: card.expanded ? 90 : 0
            font.pixelSize: 12
            color: Theme.inkSoft
            Behavior on rotation {
                enabled: !card.calm
                NumberAnimation { duration: Theme.durationQuick }
            }
        }

        Text {
            id: titleText
            x: chevron.x + 18
            y: card.pad
            width: header.width - x - card.pad
            text: card.title
            elide: card.expanded ? Text.ElideNone : Text.ElideRight
            wrapMode: card.expanded ? Text.Wrap : Text.NoWrap
            maximumLineCount: card.expanded ? 4 : 1
            font.family: Theme.fontBody
            font.pixelSize: card.framed ? Theme.smallSize + 1 : 13
            font.weight: Font.DemiBold
            color: Theme.ink
        }

        Text {
            id: subtitleText
            x: titleText.x
            y: titleText.y + titleText.height + 2
            width: titleText.width
            visible: card.subtitle.length > 0
            text: card.subtitle
            elide: Text.ElideRight
            font.family: Theme.fontBody
            font.pixelSize: 12
            color: Theme.inkSoft
        }

        MouseArea {
            id: headerMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                card.forceActiveFocus()
                card.toggle()
            }
        }
    }

    Item {
        id: body
        x: 0
        y: header.height
        width: card.width
        height: card.expanded ? inner.height + card.pad : 0
        clip: true
        visible: height > 0

        Behavior on height {
            enabled: !card.calm
            NumberAnimation { duration: Theme.durationBase; easing.type: Easing.OutCubic }
        }

        Item {
            id: inner
            x: card.pad + (card.framed ? 0 : 18)
            y: 0
            width: card.width - x - card.pad
            height: childrenRect.height
        }
    }
}
