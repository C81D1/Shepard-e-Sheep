pragma ComponentBehavior: Bound
import QtQuick
import "components"

// The Ledger — everything the sheep has done, newest first, undoable.
Window {
    id: ledger

    width: 640
    height: 520
    title: "The Ledger"
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"

    signal wantsClose()

    property int filterIndex: 0

    // Data from the C++ Backend, passed in by the pet window as `store`:
    // [{ day, date ("yyyy-MM-dd"), items: [{ id, time, text, undone, canUndo }] }],
    // newest first. Without it the history is empty.
    property var store: null
    readonly property var history: ledger.store ? ledger.store.ledgerHistory : []

    readonly property var rows: buildRows()

    function dateKey(d) {
        return Qt.formatDate(d, "yyyy-MM-dd")
    }

    // Filters: 0 Today, 1 This week (the last 7 days), 2 Everything, 3 Undone.
    function buildRows() {
        var today = new Date()
        var todayKey = dateKey(today)
        var weekAgo = new Date(today.getFullYear(), today.getMonth(), today.getDate() - 6)
        var weekKey = dateKey(weekAgo)
        var out = []
        for (var g = 0; g < ledger.history.length; g++) {
            var group = ledger.history[g]
            if (ledger.filterIndex === 0 && group.date !== todayKey)
                continue
            if (ledger.filterIndex === 1 && group.date < weekKey)
                continue
            var kept = []
            for (var i = 0; i < group.items.length; i++) {
                var item = group.items[i]
                if (ledger.filterIndex === 3 && !item.undone)
                    continue
                kept.push(item)
            }
            if (kept.length === 0)
                continue
            out.push({ kind: "day", label: group.day })
            for (var j = 0; j < kept.length; j++)
                out.push({ kind: "entry", entry: kept[j] })
        }
        return out
    }

    PaperPanel {
        anchors.fill: parent
        title: "The Ledger"
        subtitle: "Everything I've done, newest first. Undo any of it."
        footer: "I only ever do what you've allowed."
        onCloseRequested: ledger.wantsClose()

        content: Item {
            anchors.fill: parent

            Row {
                id: filters
                anchors.left: parent.left
                anchors.leftMargin: Theme.space6
                anchors.top: parent.top
                spacing: Theme.space2

                Repeater {
                    model: ["Today", "This week", "Everything", "Undone"]

                    delegate: Rectangle {
                        id: chip
                        required property int index
                        required property var modelData

                        readonly property bool active: ledger.filterIndex === index

                        width: chipText.width + Theme.space4
                        height: 30
                        radius: height / 2
                        color: chip.active ? Theme.pastureDeep : Theme.paper
                        border.color: chip.active ? Theme.pastureDeep : Theme.ink
                        border.width: Theme.hairline

                        Text {
                            id: chipText
                            anchors.centerIn: parent
                            text: chip.modelData
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.smallSize + 1
                            font.weight: Font.DemiBold
                            color: chip.active ? Theme.fleece : Theme.ink
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: ledger.filterIndex = chip.index
                        }
                    }
                }
            }

            Flickable {
                id: flick
                anchors.left: parent.left
                anchors.leftMargin: Theme.space6
                anchors.right: parent.right
                anchors.rightMargin: Theme.space6
                anchors.top: filters.bottom
                anchors.topMargin: Theme.space3
                anchors.bottom: parent.bottom
                contentWidth: width
                contentHeight: entries.height
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                Column {
                    id: entries
                    width: flick.width
                    spacing: 0

                    Text {
                        width: entries.width
                        topPadding: Theme.space4
                        visible: ledger.rows.length === 0
                        text: ledger.history.length === 0 ? "Nothing yet. I'll write down everything I do."
                            : ledger.filterIndex === 0 ? "Nothing today so far."
                            : ledger.filterIndex === 1 ? "Nothing in the last week."
                            : "Nothing has been undone."
                        wrapMode: Text.WordWrap
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.bodySize
                        color: Theme.inkSoft
                    }

                    Repeater {
                        model: ledger.rows

                        delegate: Item {
                            id: row
                            required property var modelData

                            readonly property bool entryHovered: entryMouse.containsMouse
                            // Clicking an entry's text opens it to show the whole line.
                            property bool open: false

                            width: entries.width
                            height: row.modelData.kind === "day" ? 40 : (row.open ? Math.max(54, entryText.height + 24) : 54)

                            // Day header
                            Text {
                                visible: row.modelData.kind === "day"
                                anchors.left: parent.left
                                anchors.bottom: parent.bottom
                                anchors.bottomMargin: 8
                                text: row.modelData.kind === "day" ? row.modelData.label : ""
                                font.family: Theme.fontCharacter
                                font.pixelSize: Theme.bodySize
                                color: Theme.ink
                            }

                            Rectangle {
                                visible: row.modelData.kind === "day"
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                anchors.bottomMargin: 4
                                height: 1
                                color: Theme.paperEdge
                            }

                            // Entry
                            Rectangle {
                                visible: row.modelData.kind === "entry"
                                anchors.fill: parent
                                anchors.topMargin: 2
                                anchors.bottomMargin: 2
                                radius: 10
                                color: row.entryHovered ? Theme.fleece : Theme.paper
                                border.color: Theme.paperEdge
                                border.width: Theme.hairline
                            }

                            Rectangle {
                                visible: row.modelData.kind === "entry"
                                x: Theme.space3
                                anchors.verticalCenter: parent.verticalCenter
                                width: 8
                                height: 8
                                radius: 4
                                color: row.modelData.kind === "entry" && row.modelData.entry.undone
                                       ? Theme.inkSoft : Theme.pastureDeep
                            }

                            Text {
                                visible: row.modelData.kind === "entry"
                                x: 34
                                anchors.verticalCenter: parent.verticalCenter
                                text: row.modelData.kind === "entry" ? row.modelData.entry.time : ""
                                font.family: Theme.fontCharacter
                                font.pixelSize: Theme.smallSize
                                color: Theme.inkSoft
                            }

                            Text {
                                id: entryText
                                visible: row.modelData.kind === "entry"
                                x: 86
                                width: parent.width - 86 - 120
                                anchors.verticalCenter: parent.verticalCenter
                                text: row.modelData.kind === "entry" ? row.modelData.entry.text : ""
                                elide: row.open ? Text.ElideNone : Text.ElideRight
                                wrapMode: row.open ? Text.WrapAnywhere : Text.NoWrap
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.bodySize
                                font.strikeout: row.modelData.kind === "entry" && row.modelData.entry.undone
                                color: row.modelData.kind === "entry" && row.modelData.entry.undone
                                       ? Theme.inkSoft : Theme.ink
                            }

                            Text {
                                visible: row.modelData.kind === "entry" && row.modelData.entry.undone
                                anchors.right: undoButton.left
                                anchors.rightMargin: Theme.space2
                                anchors.verticalCenter: parent.verticalCenter
                                text: "undone"
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.smallSize
                                color: Theme.inkSoft
                            }

                            PaperButton {
                                id: undoButton
                                visible: row.modelData.kind === "entry"
                                anchors.right: parent.right
                                anchors.rightMargin: Theme.space3
                                anchors.verticalCenter: parent.verticalCenter
                                text: row.modelData.kind === "entry" && row.modelData.entry.undone
                                      ? "Redo" : "Undo"
                                // Only completed moves can be moved back.
                                enabled: row.modelData.kind === "entry" && row.modelData.entry.canUndo === true
                                onClicked: if (ledger.store && row.modelData.kind === "entry") ledger.store.undoAction(row.modelData.entry.id)
                            }

                            // Leaves the Undo button uncovered, so its clicks reach it.
                            MouseArea {
                                id: entryMouse
                                visible: row.modelData.kind === "entry"
                                anchors.fill: parent
                                anchors.rightMargin: 120
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: row.open = !row.open
                            }

                            Accessible.role: row.modelData.kind === "entry" ? Accessible.Button : Accessible.StaticText
                            Accessible.name: row.modelData.kind === "entry" ? row.modelData.entry.text : row.modelData.label
                            Accessible.onPressAction: if (row.modelData.kind === "entry") row.open = !row.open
                        }
                    }
                }
            }
        }
    }
}
