pragma ComponentBehavior: Bound
import QtQuick
import "."

// The learning map: what the sheep has learned, drawn as ink on paper.
// Folders and file types are dots joined by ink lines (one per learned
// pattern); gaps and corrections hang off them on dashed rose lines.
//
// Drag the paper to pan, use the wheel or the buttons to zoom, hover a dot
// to highlight its lines, click it for details. graph comes from
// Backend.learningGraph ({ nodes, edges, truncated }); patterns from
// Backend.learnedPatterns, for the Edit form. Labels are folder names and
// types; full paths only appear in the details.
Column {
    id: map

    property var graph: ({})
    property var patterns: []
    property bool calm: false
    property var filters: ({ folder: true, type: true, gap: true, correction: true })
    property real zoom: 1.0
    property real panX: 0
    property real panY: 0
    property string hoveredId: ""
    property string selectedId: ""
    property int editingId: -1
    property string editMessage: ""

    signal forgetRequested(int patternId)
    // The owner saves and returns whether it worked (see finishEdit).
    signal saveRequested(int patternId, string fileType, string folder)

    readonly property var nodes: map.graph && map.graph.nodes ? map.graph.nodes : []
    readonly property var edges: map.graph && map.graph.edges ? map.graph.edges : []
    readonly property var shownNodes: map.nodes.filter(function (n) { return map.filters[n.kind] !== false })
    readonly property var shownIds: {
        var ids = {}
        for (var i = 0; i < map.shownNodes.length; ++i) ids[map.shownNodes[i].id] = map.shownNodes[i]
        return ids
    }
    readonly property var shownEdges: map.edges.filter(function (e) {
        return map.shownIds[e.from] !== undefined && map.shownIds[e.to] !== undefined
    })
    readonly property var selectedNode: map.shownIds[map.selectedId] !== undefined ? map.shownIds[map.selectedId] : null
    readonly property string focusId: map.hoveredId.length > 0 ? map.hoveredId : map.selectedId

    function setFilter(kind, on) {
        var f = {}
        for (var k in map.filters) f[k] = map.filters[k]
        f[kind] = on
        map.filters = f
        if (map.selectedNode === null) map.selectedId = ""
    }
    function zoomBy(factor) { map.zoom = Math.max(0.5, Math.min(3.0, map.zoom * factor)) }
    function resetView() { map.zoom = 1.0; map.panX = 0; map.panY = 0 }
    function select(id) { map.selectedId = (map.selectedId === id) ? "" : id; map.editingId = -1 }
    function touches(edge, id) { return id.length > 0 && (edge.from === id || edge.to === id) }
    function patternInfo(id) {
        for (var i = 0; i < map.patterns.length; ++i)
            if (map.patterns[i].id === id) return map.patterns[i]
        return null
    }
    function beginEdit(id) {
        var p = map.patternInfo(id)
        map.editingId = id
        map.editMessage = ""
        mapEditor.begin(p ? (p.type || p.from) : "", p ? (p.destination || "") : "")
    }
    // Called by the owner after saveRequested.
    function finishEdit(ok, message) {
        if (ok) map.editingId = -1
        else mapEditor.message = message
    }
    function kindLabel(kind) {
        if (kind === "folder") return "Folder"
        if (kind === "type") return "File type"
        if (kind === "gap") return "Something I couldn't handle"
        if (kind === "correction") return "You corrected me"
        return kind
    }

    spacing: 8

    // ---- filters and zoom ----
    // Sized from the buttons, plus 1 px above and below for their borders.
    // (A fixed 30 px put the 34 px buttons at y = -2, and the clipping body
    // of the ExpandableCard around the map cut their tops off.)
    Item {
        width: map.width
        height: Math.max(filterRow.implicitHeight, zoomRow.implicitHeight) + 2

        Row {
            id: filterRow
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            spacing: 6

            Repeater {
                model: [
                    { kind: "folder", label: "Folders" },
                    { kind: "type", label: "Types" },
                    { kind: "gap", label: "Gaps" },
                    { kind: "correction", label: "Corrections" }
                ]
                delegate: PaperButton {
                    id: chip
                    required property var modelData
                    text: (map.filters[chip.modelData.kind] !== false ? "\u2713 " : "") + chip.modelData.label
                    primary: map.filters[chip.modelData.kind] !== false
                    onClicked: map.setFilter(chip.modelData.kind, map.filters[chip.modelData.kind] === false)
                }
            }
        }

        Row {
            id: zoomRow
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: 6

            PaperButton { text: "\u2212"; onClicked: map.zoomBy(1 / 1.25) }
            PaperButton { text: "+"; onClicked: map.zoomBy(1.25) }
            PaperButton { text: "Reset"; onClicked: map.resetView() }
        }
    }

    // ---- the paper ----
    Item {
        id: viewport
        width: map.width
        height: 300
        clip: true

        Rectangle {
            anchors.fill: parent
            radius: 10
            color: Theme.fleece
            border.color: Theme.paperEdge
            border.width: Theme.hairline
        }

        // Pan and zoom on the paper itself; dots sit above and take their own clicks.
        MouseArea {
            id: panArea
            anchors.fill: parent
            property real startX: 0
            property real startY: 0
            property real startPanX: 0
            property real startPanY: 0
            preventStealing: true // the page's Flickable must not take the drag
            cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
            onPressed: (mouse) => {
                panArea.startX = mouse.x
                panArea.startY = mouse.y
                panArea.startPanX = map.panX
                panArea.startPanY = map.panY
            }
            onPositionChanged: (mouse) => {
                if (!panArea.pressed) return
                map.panX = panArea.startPanX + mouse.x - panArea.startX
                map.panY = panArea.startPanY + mouse.y - panArea.startY
            }
            onWheel: (wheel) => map.zoomBy(wheel.angleDelta.y > 0 ? 1.1 : 1 / 1.1)
        }

        Item {
            id: scene
            width: viewport.width
            height: viewport.height
            x: map.panX
            y: map.panY
            scale: map.zoom
            transformOrigin: Item.Center

            Behavior on scale {
                enabled: !map.calm
                NumberAnimation { duration: Theme.durationQuick }
            }

            Canvas {
                id: ink
                anchors.fill: parent
                property var edgesToDraw: map.shownEdges
                property string focusNode: map.focusId
                onEdgesToDrawChanged: ink.requestPaint()
                onFocusNodeChanged: ink.requestPaint()
                onWidthChanged: ink.requestPaint()
                onHeightChanged: ink.requestPaint()
                onPaint: {
                    var ctx = ink.getContext("2d")
                    ctx.reset()
                    var list = ink.edgesToDraw
                    for (var i = 0; i < list.length; ++i) {
                        var e = list[i]
                        var a = map.shownIds[e.from], b = map.shownIds[e.to]
                        if (!a || !b) continue
                        var lit = map.touches(e, ink.focusNode)
                        var dim = ink.focusNode.length > 0 && !lit
                        var soft = e.kind === "gap" || e.kind === "correction"
                        ctx.globalAlpha = dim ? 0.18 : (lit ? 1.0 : 0.7)
                        ctx.strokeStyle = soft ? Theme.rose : Theme.ink
                        ctx.lineWidth = (lit ? 2.6 : 1.2) + (soft ? 0 : (e.weight || 0) * 1.2)
                        ctx.setLineDash(soft ? [5, 4] : [])
                        ctx.beginPath()
                        ctx.moveTo(a.x * ink.width, a.y * ink.height)
                        ctx.lineTo(b.x * ink.width, b.y * ink.height)
                        ctx.stroke()
                    }
                }
            }

            Repeater {
                model: map.shownNodes
                delegate: Rectangle {
                    id: dot
                    required property var modelData
                    readonly property bool lit: map.focusId === dot.modelData.id
                    readonly property bool soft: dot.modelData.kind === "gap" || dot.modelData.kind === "correction"
                    x: dot.modelData.x * scene.width - dot.width / 2
                    y: dot.modelData.y * scene.height - dot.height / 2
                    width: Math.min(120, dotLabel.implicitWidth + 16)
                    height: 22
                    radius: dot.modelData.kind === "type" ? 4 : 11
                    color: dot.modelData.kind === "type" ? Theme.wheat
                         : dot.soft ? Theme.paper : Theme.paper
                    border.color: dot.soft ? Theme.rose : Theme.ink
                    border.width: dot.lit || map.selectedId === dot.modelData.id ? 2.4 : Theme.hairline
                    Accessible.role: Accessible.Button
                    Accessible.name: dot.modelData.label

                    Text {
                        id: dotLabel
                        anchors.centerIn: parent
                        width: Math.min(dotLabel.implicitWidth, 104)
                        text: dot.modelData.label
                        elide: Text.ElideRight
                        font.family: Theme.fontBody
                        font.pixelSize: 11
                        color: dot.soft ? Theme.roseDeep : Theme.ink
                    }

                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onEntered: map.hoveredId = dot.modelData.id
                        onExited: if (map.hoveredId === dot.modelData.id) map.hoveredId = ""
                        onClicked: map.select(dot.modelData.id)
                    }
                }
            }
        }

        Text {
            id: hoverNote
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            anchors.margins: 8
            visible: map.hoveredId.length > 0 && map.shownIds[map.hoveredId] !== undefined
            text: hoverNote.visible ? map.shownIds[map.hoveredId].label + "  \u00b7  " + map.kindLabel(map.shownIds[map.hoveredId].kind) : ""
            font.family: Theme.fontBody
            font.pixelSize: 11
            color: Theme.inkSoft
        }

        Text {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 8
            visible: !!(map.graph && map.graph.truncated)
            text: "Showing the strongest patterns only."
            font.family: Theme.fontBody
            font.pixelSize: 11
            color: Theme.inkSoft
        }

        Column {
            anchors.centerIn: parent
            visible: map.nodes.length === 0
            spacing: 4

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Nothing on the map yet."
                font.family: Theme.fontCharacter
                font.pixelSize: 15
                color: Theme.ink
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Show me where a loose file goes and I'll draw it here."
                font.family: Theme.fontBody
                font.pixelSize: 12
                color: Theme.inkSoft
            }
        }

        Text {
            anchors.centerIn: parent
            visible: map.nodes.length > 0 && map.shownNodes.length === 0
            text: "Everything is filtered out."
            font.family: Theme.fontBody
            font.pixelSize: 12
            color: Theme.inkSoft
        }
    }

    // ---- details of the clicked dot ----
    Rectangle {
        width: map.width
        height: details.height + 16
        visible: map.selectedNode !== null
        radius: 10
        color: Theme.paper
        border.color: Theme.paperEdge
        border.width: Theme.hairline

        Column {
            id: details
            x: 10
            y: 8
            width: parent.width - 20
            spacing: 4

            Text {
                width: parent.width
                text: map.selectedNode ? map.selectedNode.label + "  \u00b7  " + map.kindLabel(map.selectedNode.kind) : ""
                font.family: Theme.fontBody
                font.pixelSize: 13
                font.weight: Font.DemiBold
                color: Theme.ink
            }

            Text {
                width: parent.width
                text: map.selectedNode ? map.selectedNode.detail : ""
                wrapMode: Text.WrapAnywhere
                font.family: Theme.fontBody
                font.pixelSize: 12
                color: Theme.inkSoft
            }

            Repeater {
                model: map.selectedNode ? (map.selectedNode.patterns || []) : []
                delegate: Item {
                    id: patRow
                    required property var modelData
                    readonly property var info: map.patternInfo(patRow.modelData)
                    width: parent ? parent.width : 0
                    height: 30

                    Text {
                        anchors.left: parent.left
                        anchors.right: patButtons.left
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        text: patRow.info ? "." + (patRow.info.type || patRow.info.from) + " \u2192 " + patRow.info.to
                                            + (typeof patRow.info.score === "number" ? "  \u00b7  score " + patRow.info.score.toFixed(2) : "")
                                          : "pattern #" + patRow.modelData
                        elide: Text.ElideRight
                        font.family: Theme.fontBody
                        font.pixelSize: 12
                        color: Theme.ink
                    }

                    Row {
                        id: patButtons
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 6

                        PaperButton {
                            text: "Edit"
                            onClicked: map.beginEdit(patRow.modelData)
                        }

                        PaperButton {
                            text: "Forget"
                            onClicked: map.forgetRequested(patRow.modelData)
                        }
                    }
                }
            }

            PatternRuleEditor {
                id: mapEditor
                width: parent.width
                visible: map.editingId >= 0
                onSaveRequested: (type, folder) => map.saveRequested(map.editingId, type, folder)
                onCancelled: map.editingId = -1
            }
        }
    }
}
