pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs
import QtQuick.Window
import "components"

// eSheep Shepard — the main application window.
//
// A playful, nostalgia-tinged desktop utility: a frameless paper window with a
// stitched sidebar, a rich "Home" that feels like visiting your sheep's little
// house, and fuller sections for Intelligence, Files, System, Security, Activity
// and Settings. The data comes from the C++ Backend (passed in as `store`);
// without it the lists are empty and the cards show their empty states.
Window {
    id: app
    flags: Qt.FramelessWindowHint | Qt.Window
    width: 1040
    height: 720
    minimumWidth: 960
    minimumHeight: 640
    color: "transparent"
    visible: false
    title: "eSheep Shepard"

    property int currentIndex: 0
    property int moodIndex: 0
    // The permission level, set by the pet window from the backend. The user's
    // choice is reported with charmPicked(); this window never sets it itself.
    property string charm: "observe"
    signal charmPicked(string level)

    // Dancing to music is opt-in. The pet window owns the real state and
    // listens for musicToggled().
    property bool musicOn: false
    signal musicToggled(bool on)

    readonly property var navModel: [
        { icon: "heart", label: "Home" },
        { icon: "note", label: "Intelligence" },
        { icon: "folder", label: "Files" },
        { icon: "activity", label: "System" },
        { icon: "bell", label: "Security" },
        { icon: "ledger", label: "Activity" },
        { icon: "settings", label: "Settings" }
    ]
    readonly property var pageTitles: [
        "Home", "Intelligence", "Files", "System", "Security", "Activity", "Settings"
    ]
    readonly property var pageSubtitles: [
        "A little look at how your sheep is doing.",
        "What the sheep has learned from watching you.",
        "Things that have piled up, and what I'd do about them.",
        "How the computer is feeling today.",
        "Anything that's caught my eye, explained plainly.",
        "What I've been up to while you were away.",
        "How the sheep should behave."
    ]
    readonly property var statusMessages: [
        "The sheep is in. Tea's on.",
        "Still learning the ropes.",
        "Nothing a little tidying wouldn't fix.",
        "All systems cosy.",
        "Nothing alarming. I'll keep watch.",
        "Quiet day so far.",
        "You're in charge."
    ]
    readonly property var moods: [
        "Feeling cosy.",
        "A little curious.",
        "Quite content.",
        "Keeping watch."
    ]

    // ---- data -------------------------------------------------------------
    // Everything below comes from the C++ Backend, passed in by the pet window
    // as `store` (docs/UI_INTEGRATION.md section 5.1). Without it (the PySide6
    // preview) the lists are empty and each card shows its empty state.
    property var store: null

    readonly property var statusRows: app.store ? app.store.statusRows : []
    readonly property var noticed: app.store ? app.store.noticed : []
    readonly property var suggestions: app.store ? app.store.suggestions : []
    readonly property var recentActions: app.store ? app.store.recentActions : []
    readonly property real learningConfidence: app.store ? app.store.learningConfidence : 0
    readonly property int patternsThisWeek: app.store ? app.store.patternsThisWeek : 0
    readonly property var learnedPatterns: app.store ? app.store.learnedPatterns : []
    readonly property var toTidy: app.store ? app.store.toTidy : []
    readonly property var duplicates: app.store ? app.store.duplicates : []
    readonly property var looseFiles: app.store ? app.store.looseFiles : []
    readonly property bool scanning: app.store ? app.store.scanning : false
    readonly property string filesMessage: app.store ? app.store.filesMessage : ""
    readonly property bool duplicateCheckOff: app.store ? app.store.duplicateCheckOff : true
    readonly property var storage: app.store ? app.store.storage : ({})
    readonly property bool storageKnown: !!(app.storage && app.storage.freeText)
    readonly property var storageBreakdown: app.store ? app.store.storageBreakdown : []
    readonly property int healthScore: app.store ? app.store.healthScore : -1
    readonly property var healthNotes: app.store ? app.store.healthNotes : []
    readonly property var flaggedItems: app.store ? app.store.flaggedItems : []
    readonly property var startupApps: app.store ? app.store.startupApps : []
    readonly property var activityLog: app.store ? app.store.activityLog : []
    readonly property var activitySummary: app.store ? app.store.activitySummary : []
    readonly property var watchedFolders: app.store ? app.store.watchedFolders : []
    readonly property var gapLog: app.store ? app.store.gapLog : []
    readonly property var learningGraph: app.store ? app.store.learningGraph : ({ nodes: [], edges: [], truncated: false })
    readonly property var pendingImport: app.store ? app.store.pendingImport : ({ state: "none" })
    readonly property string learningMessage: app.store ? app.store.learningMessage : ""
    // Asking Kiro CLI for sorting rules; see Backend::askKiro.
    readonly property var kiro: app.store ? app.store.kiro : ({ state: "idle" })
    readonly property bool kiroBusy: app.kiro.state === "starting" || app.kiro.state === "working"
    // The last keyword search, filled by runSearch().
    property var searchResults: []
    property bool searched: false

    // Picks a JSON sorting-rules file. The backend only reads it as data,
    // checks it, and practises it in an empty folder before asking.
    FileDialog {
        id: rulesPicker
        title: "Pick a sorting-rules file"
        nameFilters: ["Sorting rules (*.json)"]
        onAccepted: app.importRulesFrom(rulesPicker.selectedFile.toString())
    }

    // Picks where a loose file goes. The backend only accepts folders inside
    // the watched folders, and FileOrganizer checks the move again.
    FolderDialog {
        id: loosePicker
        property int fileIndex: -1
        title: "Where does this file go?"
        onAccepted: app.moveLoose(loosePicker.fileIndex, loosePicker.selectedFolder.toString())
    }

    // Fixed text, not data.
    readonly property var lookFor: [
        "Files with double extensions",
        "Executables turning up in Downloads",
        "Things you don't usually download"
    ]

    // ---- helpers ----------------------------------------------------------
    function toneColor(tone) {
        if (tone === "pasture") return Theme.pasture
        if (tone === "slate") return Theme.slate
        if (tone === "wheat") return Theme.wheat
        if (tone === "rose") return Theme.rose
        return Theme.inkSoft
    }
    function recentColor(kind) {
        if (kind === "done") return Theme.pasture
        if (kind === "skip") return Theme.slate
        if (kind === "learn") return Theme.wheat
        return Theme.inkSoft
    }
    function kindColor(kind) {
        if (kind === "tidy") return Theme.pasture
        if (kind === "learn") return Theme.wheat
        if (kind === "skip") return Theme.slate
        if (kind === "alert") return Theme.rose
        return Theme.inkSoft
    }
    function confidenceLabel(c) {
        if (c >= 0.75) return "fairly sure"
        if (c >= 0.5) return "pretty sure"
        return "not sure yet"
    }
    function charmColor(c) {
        if (c === "suggest") return Theme.wheat
        if (c === "approve") return Theme.pasture
        if (c === "automate") return Theme.brass
        return Theme.slate
    }
    function charmLabel(c) {
        if (c === "suggest") return "Suggest"
        if (c === "approve") return "Approve"
        if (c === "automate") return "Automate"
        return "Observe"
    }

    // ---- actions -----------------------------------------------------------
    // Section 5.3 of docs/UI_INTEGRATION.md. The backend does the work (file
    // moves run on its worker thread) and the lists update themselves. Each
    // choice is also reported with a section 5.4 signal. Flags have no
    // backend yet.
    signal tidyRequested(int index)
    signal duplicateResolved(int index)
    signal flagDismissed(int index)

    function confirmPattern(id) { if (app.store) app.store.confirmPattern(id) }
    function forgetPattern(id) { if (app.store) app.store.forgetPattern(id) }
    // One loose file and its "Put it in…" button.
    component LooseRow: Item {
        id: looseRow
        property var file: ({})
        property int fileIndex: -1
        // Sized from the button, plus 1 px above and below for its border
        // (28 px cut 3 px off the top inside the clipping "more" card).
        height: looseButton.implicitHeight + 2

        Text {
            anchors.left: parent.left
            anchors.right: looseButton.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            text: (looseRow.file.name || "") + "  \u00b7  in " + (looseRow.file.folder || "")
            font.family: Theme.fontBody
            font.pixelSize: 12
            color: Theme.ink
            elide: Text.ElideMiddle
        }

        PaperButton {
            id: looseButton
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: "Put it in\u2026"
            onClicked: app.pickFolderFor(looseRow.fileIndex)
        }
    }

    // Expandable cards open instantly while "Calm motion" is on.
    readonly property bool calmMotion: !!app.settingValue("calm_motion", false)
    // Gaps grouped by kind, in first-seen order: [{ kind, items }].
    readonly property var gapGroups: {
        var groups = [], index = {}
        for (var i = 0; i < app.gapLog.length; ++i) {
            var g = app.gapLog[i]
            if (index[g.kind] === undefined) {
                index[g.kind] = groups.length
                groups.push({ kind: g.kind, items: [] })
            }
            groups[index[g.kind]].items.push(g)
        }
        return groups
    }
    // "Edit" on a pattern: the backend validates and saves the new rule.
    property int editingPatternId: -1
    function savePatternRule(id, type, folder) { return app.store ? app.store.setPatternRule(id, type, folder) : false }
    function forgetAllPatterns() { if (app.store) app.store.forgetEverything() }
    function tidyItem(i) { app.tidyRequested(i); if (app.store) app.store.tidyGroup(i) }
    // "Put it in…": the user shows the sheep where a loose file goes.
    function moveLoose(i, folderUrl) { if (app.store) app.store.moveLooseFile(i, folderUrl) }
    function pickFolderFor(i) {
        var f = app.looseFiles[i]
        if (!f) return
        loosePicker.fileIndex = i
        loosePicker.currentFolder = "file:///" + f.folderPath
        loosePicker.open()
    }
    function scoreText(s) { return (typeof s === "number") ? "  \u00b7  score " + s.toFixed(2) : "" }
    // "Not there": a correction; the sheep trusts that pattern less.
    function notThere(i) { if (app.store) app.store.notThere(i) }
    function runSearch(q) {
        app.searchResults = (app.store && q.trim().length > 0) ? app.store.search(q) : []
        app.searched = q.trim().length > 0
    }
    function importRulesFrom(url) { if (app.store) app.store.importRules(url) }
    // "Let me help" on a Home suggestion: go to the page that deals with it, or open
    // the Notebook (page -2). Nothing is changed by this click; it only shows the place.
    signal notebookRequested()
    function helpWith(suggestion) {
        if (!suggestion || suggestion.page === undefined) return
        if (suggestion.page === -2) { app.notebookRequested(); return }
        if (suggestion.page >= 0 && suggestion.page < app.navModel.length) app.currentIndex = suggestion.page
    }
    function askKiro() { if (app.store) app.store.askKiro() }
    function cancelKiro() { if (app.store) app.store.cancelKiro() }
    function approveImport() { if (app.store) app.store.approveImport() }
    function cancelImport() { if (app.store) app.store.cancelImport() }
    // The handoff preview is plain text from the backend; it is only shown.
    property bool handoffShown: false
    property string handoffPreview: ""
    property string handoffPath: ""
    function toggleHandoffPreview() {
        app.handoffShown = !app.handoffShown
        if (app.handoffShown) app.handoffPreview = app.store ? app.store.handoffText() : ""
    }
    function writeHandoff() {
        if (!app.store) return
        app.handoffPath = app.store.writeHandoff() || ""
        if (app.handoffShown) app.handoffPreview = app.store.handoffText()
    }
    function openHandoffFile() {
        if (app.handoffPath.length > 0)
            Qt.openUrlExternally("file:///" + app.handoffPath.replace(/\\/g, "/").replace(/^\/+/, ""))
    }
    function allowAutomation(id) { if (app.store) app.store.allowAutomation(id) }
    function stopAutomation(id) { if (app.store) app.store.stopAutomation(id) }
    function gapLabel(kind) {
        if (kind === "no_rule") return "No rule yet"
        if (kind === "blocked") return "Not allowed"
        if (kind === "refused") return "Couldn't move"
        if (kind === "unreadable") return "Couldn't open"
        if (kind === "import_rejected") return "Rules refused"
        return kind
    }
    function resolveDup(i) { app.duplicateResolved(i); if (app.store) app.store.keepBoth(i) }
    function setAsideDup(i) { app.duplicateResolved(i); if (app.store) app.store.setAsideDuplicates(i) }
    function dismissFlag(i) { app.flagDismissed(i); if (app.store) app.store.dismissFlag(i) }
    function setAsideFlag(i) { app.flagDismissed(i); if (app.store) app.store.setAsideFlag(i) }
    function healthLabel(s) {
        if (s >= 80) return "Cosy \u2014 " + s + "/100"
        if (s >= 60) return "Could be tidier \u2014 " + s + "/100"
        return "Needs a hand \u2014 " + s + "/100"
    }
    // Enabled only for entries the backend says can be undone (completed moves).
    function undoAction(id) { if (app.store) app.store.undoAction(id) }

    // ---- settings ----------------------------------------------------------
    // Stored by the backend (core/UiSettings). Without it, changes last for the
    // session only. The fallbacks are the values shown before settings were
    // stored, and match the C++ defaults.
    property var localSettings: ({})
    function settingValue(key, fallback) {
        var s = app.store ? app.store.settings : app.localSettings
        return (s && s[key] !== undefined) ? s[key] : fallback
    }
    function putSetting(key, value) {
        if (app.store) {
            app.store.setSetting(key, value)
        } else {
            const m = Object.assign({}, app.localSettings)
            m[key] = value
            app.localSettings = m
        }
    }

    // Short per-page reaction for the resident sheep.
    function reactToPage(i) {
        if (!app.visible) {
            return
        }
        if (i === 0) {
            cameo.lookAround()
        } else if (i === 1) {
            headSheep.lookAround()
        } else if (i === 2) {
            headSheep.sniff()
        } else if (i === 3) {
            headSheep.yawn()
        } else if (i === 4) {
            if (app.flaggedItems.length > 0) {
                headSheep.alert()
            } else {
                headSheep.lookAround()
            }
        } else if (i === 5) {
            headSheep.scratch()
        } else {
            headSheep.lookAround()
        }
    }

    onCurrentIndexChanged: {
        pageFade.restart()
        reactToPage(currentIndex)
    }

    onVisibleChanged: {
        if (visible) {
            pageFade.restart()
            cameo.lookAround()
        }
    }

    NumberAnimation {
        id: pageFade
        target: pages
        property: "opacity"
        from: 0
        to: 1
        duration: 220
        easing.type: Easing.OutQuad
    }

    Timer {
        interval: 12000
        repeat: true
        running: app.visible
        onTriggered: app.moodIndex = (app.moodIndex + 1) % app.moods.length
    }

    // ---- chrome ------------------------------------------------------------
    Item {
        id: chrome
        anchors.fill: parent

        Rectangle {
            anchors.fill: frame
            anchors.margins: -7
            radius: 25
            color: Qt.rgba(46 / 255, 42 / 255, 38 / 255, 0.05)
        }
        Rectangle {
            anchors.fill: frame
            anchors.margins: -4
            radius: 22
            color: Qt.rgba(46 / 255, 42 / 255, 38 / 255, 0.07)
        }

        Rectangle {
            id: frame
            anchors.fill: parent
            anchors.margins: 10
            radius: 18
            color: Theme.paper
            border.color: Theme.ink
            border.width: Theme.hairline
        }

        // titlebar
        Item {
            id: titlebar
            anchors.top: frame.top
            anchors.left: frame.left
            anchors.right: frame.right
            height: 48

            MouseArea {
                id: titleDrag
                anchors.fill: parent
                property real startX
                property real startY
                onPressed: (mouse) => { titleDrag.startX = mouse.x; titleDrag.startY = mouse.y }
                onPositionChanged: (mouse) => {
                    if (titleDrag.pressed) {
                        app.x += mouse.x - titleDrag.startX
                        app.y += mouse.y - titleDrag.startY
                    }
                }
            }

            Row {
                anchors.left: parent.left
                anchors.leftMargin: 20
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8

                Rectangle {
                    width: 12
                    height: 12
                    radius: 6
                    color: Theme.fleece
                    border.color: Theme.ink
                    border.width: 1.2
                    anchors.verticalCenter: parent.verticalCenter
                }

                Text {
                    text: "eSheep Shepard"
                    font.family: Theme.fontCharacter
                    font.pixelSize: 18
                    color: Theme.ink
                    anchors.verticalCenter: parent.verticalCenter
                }
            }

            Row {
                anchors.right: parent.right
                anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                spacing: 10

                Item {
                    width: 26
                    height: 26
                    anchors.verticalCenter: parent.verticalCenter

                    Rectangle {
                        anchors.fill: parent
                        radius: 13
                        color: Theme.paper
                        border.color: Theme.ink
                        border.width: Theme.hairline
                    }

                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.verticalCenter: parent.verticalCenter
                        width: 9
                        height: 1.6
                        radius: 0.8
                        color: Theme.ink
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: app.showMinimized()
                    }
                }

                Item {
                    width: 26
                    height: 26
                    anchors.verticalCenter: parent.verticalCenter

                    Rectangle {
                        anchors.fill: parent
                        radius: 13
                        color: Theme.paper
                        border.color: Theme.ink
                        border.width: Theme.hairline
                    }

                    Text {
                        anchors.centerIn: parent
                        text: "\u00d7"
                        font.family: Theme.fontBody
                        font.pixelSize: 17
                        font.weight: Font.Bold
                        color: Theme.ink
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: app.hide()
                    }
                }
            }
        }

        Rectangle {
            anchors.left: frame.left
            anchors.right: frame.right
            anchors.top: titlebar.bottom
            height: 1
            color: Theme.paperEdge
        }

        // body: sidebar + content
        Item {
            id: body
            anchors.top: titlebar.bottom
            anchors.left: frame.left
            anchors.right: frame.right
            anchors.bottom: footer.top

            NotebookTabs {
                id: nav
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.margins: 14
                width: 176
                model: app.navModel
                currentIndex: app.currentIndex
                onSelected: (index) => app.currentIndex = index
            }

            Item {
                id: content
                anchors.left: nav.right
                anchors.leftMargin: 16
                anchors.top: parent.top
                anchors.topMargin: 14
                anchors.right: parent.right
                anchors.rightMargin: 18
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 10

                // page header
                Item {
                    id: pageHeader
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 60

                    // A small resident sheep on every page except Home, so the
                    // character stays present throughout the app. It reacts when
                    // you change page, and can be petted.
                    Item {
                        id: headerSheep
                        visible: app.currentIndex !== 0
                        width: 92
                        height: 58
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.topMargin: -2

                        SheepCharacter {
                            id: headSheep
                            anchors.centerIn: parent
                            scale: 0.4
                            charm: app.charm
                            paused: !app.visible || app.currentIndex === 0
                        }

                        TapHandler {
                            onTapped: headSheep.pet()
                        }
                    }

                    Text {
                        id: pageTitle
                        x: 2
                        y: 2
                        text: app.pageTitles[app.currentIndex]
                        font.family: Theme.fontCharacter
                        font.pixelSize: 22
                        color: Theme.ink
                    }

                    Text {
                        x: 2
                        y: pageTitle.y + pageTitle.height + 1
                        text: app.pageSubtitles[app.currentIndex]
                        font.family: Theme.fontBody
                        font.pixelSize: 13
                        color: Theme.inkSoft
                    }

                    Rectangle {
                        id: hdrDot
                        x: 2
                        y: pageHeader.height - 8
                        width: 8
                        height: 8
                        radius: 4
                        color: app.charmColor(app.charm)
                    }

                    Rectangle {
                        anchors.left: hdrDot.right
                        anchors.leftMargin: 6
                        anchors.verticalCenter: hdrDot.verticalCenter
                        anchors.right: headerSheep.visible ? headerSheep.left : parent.right
                        anchors.rightMargin: headerSheep.visible ? 6 : 0
                        height: 1.4
                        color: Theme.paperEdge
                    }
                }

                Item {
                    id: pages
                    anchors.top: pageHeader.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.topMargin: 8

                    // ---- Home ----
                    Flickable {
                        anchors.fill: parent
                        visible: app.currentIndex === 0
                        contentWidth: width
                        contentHeight: homeCol.height + 8
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        Column {
                            id: homeCol
                            width: parent.width - 6
                            x: 3
                            spacing: 14

                            Row {
                                width: homeCol.width
                                spacing: 14

                                PaperCard {
                                    id: companionCard
                                    width: 320
                                    heading: "Your sheep"
                                    content: Row {
                                        width: parent.width
                                        spacing: 10

                                        Item {
                                            width: 130
                                            height: 118
                                            clip: true

                                            SheepCharacter {
                                                id: cameo
                                                anchors.centerIn: parent
                                                scale: 0.5
                                                charm: app.charm; paused: !app.visible
                                            }

                                            TapHandler {
                                                onTapped: cameo.pet()
                                            }
                                        }

                                        Column {
                                            width: parent.width - 130 - 10
                                            spacing: 6

                                            Text {
                                                text: app.moods[app.moodIndex]
                                                font.family: Theme.fontCharacter
                                                font.pixelSize: 16
                                                color: Theme.ink
                                            }

                                            Text {
                                                text: app.watchedFolders.length === 0 ? "Not watching any folders yet."
                                                      : app.watchedFolders.length === 1 ? "Watching 1 folder."
                                                      : "Watching " + app.watchedFolders.length + " folders."
                                                font.family: Theme.fontBody
                                                font.pixelSize: 12
                                                color: Theme.inkSoft
                                                width: parent.width
                                                wrapMode: Text.WordWrap
                                            }

                                            Text {
                                                text: "Wearing the " + app.charmLabel(app.charm).toLowerCase() + " bell."
                                                font.family: Theme.fontBody
                                                font.pixelSize: 11
                                                color: app.charmColor(app.charm)
                                            }
                                        }
                                    }
                                }

                                PaperCard {
                                    width: homeCol.width - 320 - 14
                                    heading: "Computer status"
                                    content: Column {
                                        width: parent.width
                                        spacing: 6

                                        Text {
                                            width: parent.width
                                            visible: app.statusRows.length === 0
                                            text: "I haven't checked the computer yet."
                                            font.family: Theme.fontBody
                                            font.pixelSize: 12
                                            color: Theme.inkSoft
                                            wrapMode: Text.WordWrap
                                        }

                                        Repeater {
                                            model: app.statusRows
                                            delegate: Item {
                                                id: stRow
                                                required property var modelData
                                                width: parent.width
                                                height: 22

                                                Rectangle {
                                                    x: 0
                                                    y: 5
                                                    width: 10
                                                    height: 10
                                                    radius: 5
                                                    color: app.toneColor(stRow.modelData.tone)
                                                }

                                                Text {
                                                    x: 20
                                                    y: 2
                                                    text: stRow.modelData.label
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 13
                                                    color: Theme.ink
                                                }

                                                Text {
                                                    anchors.right: parent.right
                                                    y: 2
                                                    text: stRow.modelData.value
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 13
                                                    font.weight: Font.DemiBold
                                                    color: Theme.ink
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            PaperCard {
                                width: homeCol.width
                                heading: "What I\u2019ve noticed"
                                content: Column {
                                    width: parent.width
                                    spacing: 6

                                    Text {
                                        width: parent.width
                                        visible: app.noticed.length === 0
                                        text: "Nothing so far. I'll mention anything worth knowing."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                        wrapMode: Text.WordWrap
                                    }

                                    Repeater {
                                        model: app.noticed
                                        delegate: Item {
                                            id: ntRow
                                            required property var modelData
                                            width: parent.width
                                            height: 22

                                            Rectangle {
                                                x: 0
                                                y: 7
                                                width: 6
                                                height: 6
                                                radius: 3
                                                color: Theme.wheat
                                            }

                                            Text {
                                                x: 16
                                                y: 2
                                                text: ntRow.modelData
                                                font.family: Theme.fontBody
                                                font.pixelSize: 13
                                                color: Theme.ink
                                                width: parent.width - 16
                                                elide: Text.ElideRight
                                            }
                                        }
                                    }
                                }
                            }

                            PaperCard {
                                width: homeCol.width
                                heading: "Suggestions"
                                content: Column {
                                    width: parent.width
                                    spacing: 8

                                    Text {
                                        width: parent.width
                                        visible: app.suggestions.length === 0
                                        text: "No suggestions right now."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                        wrapMode: Text.WordWrap
                                    }

                                    Repeater {
                                        model: app.suggestions
                                        delegate: Item {
                                            id: sgRow
                                            required property var modelData
                                            width: parent.width
                                            height: 34

                                            Rectangle {
                                                x: 0
                                                y: 9
                                                width: 8
                                                height: 8
                                                radius: 4
                                                color: app.toneColor(sgRow.modelData.tone)
                                            }

                                            Text {
                                                x: 18
                                                y: 7
                                                text: sgRow.modelData.text
                                                font.family: Theme.fontBody
                                                font.pixelSize: 13
                                                color: Theme.ink
                                                width: parent.width - 130
                                                elide: Text.ElideRight
                                            }

                                            PaperButton {
                                                anchors.right: parent.right
                                                anchors.verticalCenter: parent.verticalCenter
                                                objectName: "letMeHelpButton"
                                                text: "Let me help"
                                                visible: sgRow.modelData.page !== undefined
                                                onClicked: app.helpWith(sgRow.modelData)
                                            }
                                        }
                                    }
                                }
                            }

                            PaperCard {
                                width: homeCol.width
                                heading: "Recent actions"
                                content: Column {
                                    width: parent.width
                                    spacing: 4

                                    Text {
                                        width: parent.width
                                        visible: app.recentActions.length === 0
                                        text: "Nothing yet. My doings will show up here."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                        wrapMode: Text.WordWrap
                                    }

                                    Repeater {
                                        model: app.recentActions
                                        delegate: Item {
                                            id: raRow
                                            required property var modelData
                                            width: parent.width
                                            height: 22

                                            Text {
                                                x: 0
                                                y: 2
                                                text: raRow.modelData.time
                                                font.family: Theme.fontBody
                                                font.pixelSize: 12
                                                color: Theme.inkSoft
                                                width: 64
                                            }

                                            Rectangle {
                                                x: 70
                                                y: 7
                                                width: 8
                                                height: 8
                                                radius: 4
                                                color: app.recentColor(raRow.modelData.kind)
                                            }

                                            Text {
                                                x: 86
                                                y: 2
                                                text: raRow.modelData.text
                                                font.family: Theme.fontBody
                                                font.pixelSize: 13
                                                color: Theme.ink
                                                width: parent.width - 86
                                                elide: Text.ElideRight
                                            }
                                        }
                                    }
                                }
                            }

                            PaperCard {
                                width: homeCol.width
                                heading: "Learning progress"
                                content: Column {
                                    width: parent.width
                                    spacing: 10

                                    Item {
                                        width: parent.width
                                        height: 16

                                        Text {
                                            anchors.left: parent.left
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: app.learnedPatterns.length === 1 ? "1 pattern learned" : app.learnedPatterns.length + " patterns learned"
                                            font.family: Theme.fontBody
                                            font.pixelSize: 13
                                            font.weight: Font.DemiBold
                                            color: Theme.ink
                                        }

                                        Text {
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: app.patternsThisWeek + " this week"
                                            font.family: Theme.fontBody
                                            font.pixelSize: 12
                                            color: Theme.inkSoft
                                        }
                                    }

                                    Item {
                                        id: learnBar
                                        width: parent.width
                                        height: 14

                                        Rectangle {
                                            anchors.fill: parent
                                            radius: 7
                                            color: Theme.fleeceShade
                                            border.color: Theme.paperEdge
                                            border.width: 1
                                        }

                                        Rectangle {
                                            x: 1
                                            y: 1
                                            height: 12
                                            radius: 6
                                            color: Theme.pasture
                                            width: app.learnedPatterns.length === 0 ? 0 : Math.max(8, Math.round(app.learningConfidence * (learnBar.width - 2)))
                                        }
                                    }

                                    Text {
                                        text: app.learnedPatterns.length === 0 ? "Nothing learned yet. I'll pick things up as you go."
                                              : "Confidence " + Math.round(app.learningConfidence * 100) + "% \u2014 still learning your habits."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                        width: parent.width
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }
                        }
                    }

                    // ---- Intelligence ----
                    Flickable {
                        anchors.fill: parent
                        visible: app.currentIndex === 1
                        contentWidth: width
                        contentHeight: intelCol.height + 8
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        Column {
                            id: intelCol
                            width: parent.width - 6
                            x: 3
                            spacing: 14

                            ExpandableCard {
                                id: mapCard
                                width: intelCol.width
                                expanded: true
                                calm: app.calmMotion
                                title: "Learning map"
                                subtitle: {
                                    var n = (app.learningGraph.nodes || []).length
                                    return n === 0 ? "Nothing drawn yet" : n + " things, and how they connect"
                                }
                                content: LearningMap {
                                    id: learningMap
                                    width: parent.width
                                    graph: app.learningGraph
                                    patterns: app.learnedPatterns
                                    calm: app.calmMotion
                                    onForgetRequested: (id) => { app.forgetPattern(id); learningMap.selectedId = "" }
                                    onSaveRequested: (id, type, folder) => learningMap.finishEdit(app.savePatternRule(id, type, folder),
                                                                                                    app.learningMessage)
                                }
                            }

                            PaperCard {
                                width: intelCol.width
                                content: Row {
                                    width: parent.width
                                    spacing: 10

                                    Item {
                                        width: 30
                                        height: 30
                                        anchors.verticalCenter: parent.verticalCenter

                                        MenuGlyph {
                                            anchors.centerIn: parent
                                            kind: "note"
                                        }
                                    }

                                    Text {
                                        width: parent.width - 40
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: "I watch the little things you do and try to spot the rhythm. Here's what I've gathered \u2014 correct me whenever I'm off."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 13
                                        color: Theme.inkSoft
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }

                            PaperCard {
                                width: intelCol.width
                                heading: "Patterns I've learned"
                                content: Column {
                                    width: parent.width
                                    spacing: 12

                                    Repeater {
                                        model: app.learnedPatterns
                                        delegate: Column {
                                            id: lpRow
                                            required property var modelData
                                            required property int index
                                            width: parent.width
                                            spacing: 6

                                            Item {
                                                width: parent.width
                                                height: 16

                                                Text {
                                                    anchors.left: parent.left
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    text: lpRow.modelData.from + "  \u2192  " + lpRow.modelData.to
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 13
                                                    font.weight: Font.DemiBold
                                                    color: Theme.ink
                                                }

                                                Text {
                                                    anchors.right: parent.right
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    text: lpRow.modelData.count + " times"
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 12
                                                    color: Theme.inkSoft
                                                }
                                            }

                                            Item {
                                                id: lpBar
                                                width: parent.width
                                                height: 8

                                                Rectangle {
                                                    anchors.fill: parent
                                                    radius: 4
                                                    color: Theme.fleeceShade
                                                }

                                                Rectangle {
                                                    x: 0
                                                    y: 0
                                                    height: 8
                                                    radius: 4
                                                    color: lpRow.modelData.confirmed ? Theme.pasture : Theme.wheat
                                                    width: Math.max(4, Math.round(lpRow.modelData.confidence * lpBar.width))
                                                }
                                            }

                                            Item {
                                                width: parent.width
                                                height: 26

                                                Text {
                                                    anchors.left: parent.left
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    text: app.confidenceLabel(lpRow.modelData.confidence)
                                                          + (lpRow.modelData.verdict === "ask" ? "  \u00b7  I'll ask first"
                                                             : lpRow.modelData.verdict === "act" ? "  \u00b7  I move these myself"
                                                             : lpRow.modelData.verdict === "observe" ? "  \u00b7  still watching" : "")
                                                          + (lpRow.modelData.confirmed ? "  \u00b7  you confirmed this" : "")
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 12
                                                    color: Theme.inkSoft
                                                }

                                                Row {
                                                    anchors.right: parent.right
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    spacing: 6

                                                    PaperButton {
                                                        visible: !!lpRow.modelData.canAutomate || !!lpRow.modelData.automated
                                                        text: lpRow.modelData.automated ? "Ask me first" : "Let it act"
                                                        onClicked: lpRow.modelData.automated ? app.stopAutomation(lpRow.modelData.id)
                                                                                             : app.allowAutomation(lpRow.modelData.id)
                                                    }

                                                    PaperButton {
                                                        text: lpRow.modelData.confirmed ? "Got it \u2713" : "That's right"
                                                        onClicked: app.confirmPattern(lpRow.modelData.id)
                                                    }

                                                    PaperButton {
                                                        text: "Edit"
                                                        visible: app.editingPatternId !== lpRow.modelData.id
                                                        onClicked: {
                                                            app.editingPatternId = lpRow.modelData.id
                                                            lpEditor.begin(lpRow.modelData.type || lpRow.modelData.from,
                                                                           lpRow.modelData.destination || "")
                                                        }
                                                    }

                                                    PaperButton {
                                                        text: "Forget"
                                                        onClicked: app.forgetPattern(lpRow.modelData.id)
                                                    }
                                                }
                                            }

                                            ExpandableCard {
                                                width: parent.width
                                                framed: false
                                                calm: app.calmMotion
                                                title: "Details"
                                                subtitle: "pattern #" + lpRow.modelData.id
                                                content: Column {
                                                    width: parent.width
                                                    spacing: 3

                                                    Repeater {
                                                        model: [
                                                            "From: " + (lpRow.modelData.source || lpRow.modelData.from),
                                                            "To: " + (lpRow.modelData.destination || lpRow.modelData.to),
                                                            "Your answers: " + (lpRow.modelData.accepts !== undefined ? lpRow.modelData.accepts + " yes of " + lpRow.modelData.examples : "none yet"),
                                                            "Score: " + (typeof lpRow.modelData.score === "number" ? lpRow.modelData.score.toFixed(2) : "\u2014")
                                                                + "  \u00b7  " + (lpRow.modelData.verdict || "observe")
                                                        ]
                                                        delegate: Text {
                                                            id: lpDetail
                                                            required property var modelData
                                                            width: parent ? parent.width : 0
                                                            text: lpDetail.modelData
                                                            wrapMode: Text.WrapAnywhere
                                                            font.family: Theme.fontBody
                                                            font.pixelSize: 12
                                                            color: Theme.inkSoft
                                                        }
                                                    }
                                                }
                                            }

                                            PatternRuleEditor {
                                                id: lpEditor
                                                width: parent.width
                                                visible: app.editingPatternId === lpRow.modelData.id
                                                onSaveRequested: (type, folder) => {
                                                    if (app.savePatternRule(lpRow.modelData.id, type, folder))
                                                        app.editingPatternId = -1
                                                    else
                                                        lpEditor.message = app.learningMessage
                                                }
                                                onCancelled: app.editingPatternId = -1
                                            }
                                        }
                                    }

                                    Item {
                                        width: parent.width
                                        height: 70
                                        visible: app.learnedPatterns.length === 0

                                        Column {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            anchors.verticalCenter: parent.verticalCenter
                                            spacing: 6

                                            Text {
                                                anchors.horizontalCenter: parent.horizontalCenter
                                                text: "I haven't spotted any patterns yet."
                                                font.family: Theme.fontCharacter
                                                font.pixelSize: 15
                                                color: Theme.ink
                                            }

                                            Text {
                                                anchors.horizontalCenter: parent.horizontalCenter
                                                text: "Move a few files around and I'll start to catch on."
                                                font.family: Theme.fontBody
                                                font.pixelSize: 12
                                                color: Theme.inkSoft
                                            }
                                        }
                                    }
                                }
                            }

                            PaperCard {
                                width: intelCol.width
                                heading: "How proactive should I be?"
                                content: Column {
                                    width: parent.width
                                    spacing: 12

                                    Text {
                                        text: "I'll wait for your lead unless you say otherwise."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                        width: parent.width
                                        wrapMode: Text.WordWrap
                                    }

                                    StitchedSlider {
                                        width: parent.width
                                        stops: ["Shy", "Steady", "Eager"]
                                        currentIndex: app.settingValue("proactiveness", 1)
                                        onSelected: (index) => app.putSetting("proactiveness", index)
                                    }
                                }
                            }

                            PaperCard {
                                width: intelCol.width
                                heading: "Search my notes"
                                content: Column {
                                    width: parent.width
                                    spacing: 10

                                    Rectangle {
                                        width: parent.width
                                        height: 34
                                        radius: 8
                                        color: Theme.paper
                                        border.color: Theme.ink
                                        border.width: Theme.hairline

                                        TextInput {
                                            id: searchInput
                                            anchors.fill: parent
                                            anchors.leftMargin: 10
                                            anchors.rightMargin: 10
                                            verticalAlignment: TextInput.AlignVCenter
                                            maximumLength: 120
                                            selectByMouse: true
                                            font.family: Theme.fontBody
                                            font.pixelSize: 13
                                            color: Theme.ink
                                            onAccepted: app.runSearch(searchInput.text)
                                        }

                                        Text {
                                            anchors.left: parent.left
                                            anchors.leftMargin: 10
                                            anchors.verticalCenter: parent.verticalCenter
                                            visible: searchInput.text.length === 0
                                            text: "Type a few words and press Enter, like \"pdf downloads\""
                                            font.family: Theme.fontBody
                                            font.pixelSize: 12
                                            color: Theme.inkSoft
                                        }
                                    }

                                    Repeater {
                                        model: app.searchResults
                                        delegate: Text {
                                            id: hitRow
                                            required property var modelData
                                            width: parent.width
                                            text: hitRow.modelData.kind + "  \u00b7  " + hitRow.modelData.text
                                                  + (hitRow.modelData.when ? "  \u00b7  " + hitRow.modelData.when : "")
                                            font.family: Theme.fontBody
                                            font.pixelSize: 12
                                            color: Theme.ink
                                            elide: Text.ElideMiddle
                                        }
                                    }

                                    Text {
                                        visible: app.searched && app.searchResults.length === 0
                                        text: "Nothing in my notes matches all of those words."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                    }
                                }
                            }

                            PaperCard {
                                width: intelCol.width
                                heading: "Things I couldn't handle"
                                content: Column {
                                    width: parent.width
                                    spacing: 6

                                    // Grouped by kind; each group opens to show every entry.
                                    Repeater {
                                        model: app.gapGroups
                                        delegate: ExpandableCard {
                                            id: gapGroup
                                            required property var modelData
                                            width: parent.width
                                            framed: false
                                            calm: app.calmMotion
                                            title: app.gapLabel(gapGroup.modelData.kind)
                                            subtitle: gapGroup.modelData.items.length === 1 ? "1 entry"
                                                                                            : gapGroup.modelData.items.length + " entries"
                                            content: Column {
                                                width: parent.width
                                                spacing: 4

                                                Repeater {
                                                    model: gapGroup.modelData.items
                                                    delegate: Item {
                                                        id: gapRow
                                                        required property var modelData
                                                        width: parent ? parent.width : 0
                                                        height: Math.max(gapText.height, 18)

                                                        Text {
                                                            id: gapText
                                                            anchors.left: parent.left
                                                            anchors.right: gapCount.left
                                                            anchors.rightMargin: 8
                                                            text: app.gapLabel(gapRow.modelData.kind) + ": " + gapRow.modelData.detail
                                                            wrapMode: Text.WrapAnywhere
                                                            font.family: Theme.fontBody
                                                            font.pixelSize: 12
                                                            color: Theme.ink
                                                        }

                                                        Text {
                                                            id: gapCount
                                                            anchors.right: parent.right
                                                            text: gapRow.modelData.count + "\u00d7  \u00b7  " + gapRow.modelData.when
                                                            font.family: Theme.fontBody
                                                            font.pixelSize: 12
                                                            color: Theme.inkSoft
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }

                                    Text {
                                        visible: app.gapLog.length === 0
                                        text: "Nothing so far. I'll note anything I can't sort out."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                    }

                                    Item {
                                        width: parent.width
                                        height: 30

                                        Text {
                                            anchors.left: parent.left
                                            anchors.right: handoffButton.left
                                            anchors.rightMargin: 8
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: "Notes for Kiro: what I've learned and where I got stuck. No file contents, no secrets."
                                            font.family: Theme.fontBody
                                            font.pixelSize: 12
                                            color: Theme.inkSoft
                                            elide: Text.ElideRight
                                        }

                                        Row {
                                            id: handoffButton
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            spacing: 6

                                            PaperButton {
                                                text: app.handoffShown ? "Hide preview" : "Preview"
                                                onClicked: app.toggleHandoffPreview()
                                            }

                                            PaperButton {
                                                text: "Write Kiro handoff"
                                                onClicked: app.writeHandoff()
                                            }

                                            PaperButton {
                                                visible: app.handoffPath.length > 0
                                                text: "Open file"
                                                onClicked: app.openHandoffFile()
                                            }
                                        }
                                    }

                                    HandoffView {
                                        width: parent.width
                                        visible: app.handoffShown
                                        text: app.handoffPreview
                                    }
                                }
                            }

                            PaperCard {
                                width: intelCol.width
                                heading: "Import sorting rules"
                                content: Column {
                                    width: parent.width
                                    spacing: 8
                                    // ---- Let Kiro suggest the rules ----
                                    Item {
                                        id: kiroRow
                                        width: parent.width
                                        height: 30
                                        Text {
                                            anchors.left: parent.left
                                            anchors.right: kiroButtons.left
                                            anchors.rightMargin: 8
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: "Kiro can suggest rules from what I've learned. You approve them first."
                                            textFormat: Text.PlainText
                                            font.family: Theme.fontBody
                                            font.pixelSize: 12
                                            color: Theme.inkSoft
                                            elide: Text.ElideRight
                                        }
                                        Row {
                                            id: kiroButtons
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            spacing: 6
                                            PaperButton {
                                                objectName: "askKiroButton"
                                                text: app.kiroBusy ? "Stop" : "Ask Kiro"
                                                primary: !app.kiroBusy
                                                enabled: app.pendingImport.state !== "checking"
                                                onClicked: app.kiroBusy ? app.cancelKiro() : app.askKiro()
                                            }
                                        }
                                    }
                                    Text {
                                        objectName: "kiroStatus"
                                        width: parent.width
                                        visible: app.kiro.state !== "idle" && app.kiro.state !== "notInstalled"
                                                 && (app.kiro.message || "").length > 0
                                        text: app.kiro.message || ""
                                        textFormat: Text.PlainText
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: (app.kiro.state === "failed" || app.kiro.state === "blocked") ? Theme.rose : Theme.ink
                                        wrapMode: Text.WordWrap
                                    }
                                    // Kiro is not installed: say how to get it.
                                    Column {
                                        objectName: "kiroInstall"
                                        width: parent.width
                                        visible: app.kiro.state === "notInstalled"
                                        spacing: 6
                                        Text {
                                            width: parent.width
                                            text: app.kiro.state === "notInstalled" ? (app.kiro.message || "") : ""
                                            textFormat: Text.PlainText
                                            font.family: Theme.fontBody
                                            font.pixelSize: 12
                                            color: Theme.ink
                                            wrapMode: Text.WordWrap
                                        }
                                        TextEdit {
                                            id: kiroCommand
                                            visible: false
                                            text: app.kiro.installCommand || ""
                                        }
                                        Row {
                                            spacing: 6
                                            PaperButton {
                                                objectName: "copyInstallButton"
                                                text: "Copy the install line"
                                                primary: true
                                                onClicked: { kiroCommand.selectAll(); kiroCommand.copy(); kiroCommand.deselect() }
                                            }
                                            PaperButton {
                                                text: "Open Kiro's download page"
                                                onClicked: Qt.openUrlExternally(app.kiro.installPage)
                                            }
                                        }
                                    }
                                    Text {
                                        objectName: "kiroExplanation"
                                        width: parent.width
                                        visible: (app.kiro.explanation || "").length > 0
                                        text: "What Kiro said:\n" + (app.kiro.explanation || "")
                                        textFormat: Text.PlainText
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.ink
                                        wrapMode: Text.WordWrap
                                    }

                                    Item {
                                        width: parent.width
                                        height: 30

                                        Text {
                                            anchors.left: parent.left
                                            anchors.right: importButton.left
                                            anchors.rightMargin: 8
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: "Or choose a rules file you already have. I check it, try it first, then ask you."
                                            font.family: Theme.fontBody
                                            font.pixelSize: 12
                                            color: Theme.inkSoft
                                            elide: Text.ElideRight
                                        }

                                        PaperButton {
                                            id: importButton
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: "Choose a file\u2026"
                                            enabled: app.pendingImport.state !== "checking"
                                            onClicked: rulesPicker.open()
                                        }
                                    }

                                    Text {
                                        width: parent.width
                                        visible: app.learningMessage.length > 0
                                        text: app.learningMessage
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.ink
                                        wrapMode: Text.WordWrap
                                    }

                                    Repeater {
                                        model: app.pendingImport.state === "ready" ? (app.pendingImport.names || []) : []
                                        delegate: Text {
                                            id: ruleName
                                            required property var modelData
                                            text: "\u2022 " + ruleName.modelData
                                            font.family: Theme.fontBody
                                            font.pixelSize: 12
                                            color: Theme.ink
                                        }
                                    }

                                    Repeater {
                                        model: app.pendingImport.state === "rejected" ? (app.pendingImport.errors || []).slice(0, 6) : []
                                        delegate: Text {
                                            id: importError
                                            required property var modelData
                                            width: parent.width
                                            text: "\u2022 " + importError.modelData
                                            font.family: Theme.fontBody
                                            font.pixelSize: 12
                                            color: Theme.rose
                                            wrapMode: Text.WordWrap
                                        }
                                    }

                                    Row {
                                        visible: app.pendingImport.state === "ready"
                                        spacing: 6

                                        PaperButton {
                                            text: "Approve"
                                            primary: true
                                            onClicked: app.approveImport()
                                        }

                                        PaperButton {
                                            text: "Cancel"
                                            onClicked: app.cancelImport()
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // ---- Files ----
                    Flickable {
                        anchors.fill: parent
                        visible: app.currentIndex === 2
                        contentWidth: width
                        contentHeight: filesCol.height + 8
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        Column {
                            id: filesCol
                            width: parent.width - 6
                            x: 3
                            spacing: 14

                            PaperCard {
                                width: filesCol.width
                                content: Row {
                                    width: parent.width
                                    spacing: 10

                                    Item {
                                        width: 30
                                        height: 30
                                        anchors.verticalCenter: parent.verticalCenter

                                        MenuGlyph {
                                            anchors.centerIn: parent
                                            kind: "folder"
                                        }
                                    }

                                    Text {
                                        width: parent.width - 40
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: app.scanning ? "Looking through your folders\u2026"
                                            : app.filesMessage.length > 0 ? app.filesMessage
                                            : app.watchedFolders.length === 0 ? "Add a folder in the Notebook and I'll have a look through it."
                                            : (app.toTidy.length > 0 || app.duplicates.length > 0)
                                              ? "A few things have piled up. Nothing urgent \u2014 here's what I'd do, if you'd like a hand."
                                              : "I've had a look. Everything seems to be in its place."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 13
                                        color: Theme.inkSoft
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }

                            PaperCard {
                                width: filesCol.width
                                heading: "Ready to tidy"
                                content: Column {
                                    width: parent.width
                                    spacing: 10

                                    Repeater {
                                        model: app.toTidy
                                        delegate: Column {
                                            id: ttRow
                                            required property var modelData
                                            required property int index
                                            width: parent.width
                                            spacing: 4

                                            Item {
                                                width: parent.width
                                                height: 18

                                                Text {
                                                    anchors.left: parent.left
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    text: ttRow.modelData.from
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 13
                                                    font.weight: Font.DemiBold
                                                    color: Theme.ink
                                                }

                                                Text {
                                                    anchors.right: parent.right
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    text: "\u2192 " + ttRow.modelData.to
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 12
                                                    color: Theme.pastureDeep
                                                }
                                            }

                                            Text {
                                                width: parent.width
                                                text: ttRow.modelData.desc
                                                font.family: Theme.fontBody
                                                font.pixelSize: 12
                                                color: Theme.inkSoft
                                                elide: Text.ElideRight
                                            }

                                            Item {
                                                width: parent.width
                                                height: 26

                                                Text {
                                                    anchors.left: parent.left
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    text: "I'd move these to " + ttRow.modelData.to + "." + app.scoreText(ttRow.modelData.score)
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 12
                                                    color: Theme.inkSoft
                                                }

                                                Row {
                                                    anchors.right: parent.right
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    spacing: 6

                                                    PaperButton {
                                                        text: "Not there"
                                                        onClicked: app.notThere(ttRow.index)
                                                    }

                                                    PaperButton {
                                                        text: "Tidy"
                                                        primary: true
                                                        onClicked: app.tidyItem(ttRow.index)
                                                    }
                                                }
                                            }

                                            ExpandableCard {
                                                width: parent.width
                                                framed: false
                                                calm: app.calmMotion
                                                title: "Details"
                                                subtitle: (ttRow.modelData.paths || []).length + " file(s)"
                                                          + (ttRow.modelData.patternId !== undefined ? "  \u00b7  pattern #" + ttRow.modelData.patternId : "")
                                                content: Column {
                                                    width: parent.width
                                                    spacing: 3

                                                    Text {
                                                        width: parent.width
                                                        text: "Destination: " + (ttRow.modelData.destination || ttRow.modelData.to)
                                                        wrapMode: Text.WrapAnywhere
                                                        font.family: Theme.fontBody
                                                        font.pixelSize: 12
                                                        color: Theme.ink
                                                    }

                                                    Text {
                                                        width: parent.width
                                                        visible: typeof ttRow.modelData.score === "number"
                                                        text: "Score: " + (typeof ttRow.modelData.score === "number" ? ttRow.modelData.score.toFixed(2) : "")
                                                        font.family: Theme.fontBody
                                                        font.pixelSize: 12
                                                        color: Theme.ink
                                                    }

                                                    Repeater {
                                                        model: ttRow.modelData.paths || []
                                                        delegate: Text {
                                                            id: ttPath
                                                            required property var modelData
                                                            width: parent ? parent.width : 0
                                                            text: "\u2022 " + ttPath.modelData
                                                            wrapMode: Text.WrapAnywhere
                                                            font.family: Theme.fontBody
                                                            font.pixelSize: 12
                                                            color: Theme.inkSoft
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }

                                    Item {
                                        width: parent.width
                                        height: 56
                                        visible: app.toTidy.length === 0

                                        Text {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: "All tidy! Nothing left for now."
                                            font.family: Theme.fontCharacter
                                            font.pixelSize: 15
                                            color: Theme.ink
                                        }
                                    }
                                }
                            }

                            PaperCard {
                                width: filesCol.width
                                heading: "Loose files"
                                visible: app.looseFiles.length > 0
                                content: Column {
                                    width: parent.width
                                    spacing: 6

                                    Text {
                                        width: parent.width
                                        text: "Show me where one of these goes and I'll remember for next time."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                        wrapMode: Text.WordWrap
                                    }

                                    Repeater {
                                        model: app.looseFiles.slice(0, 8)
                                        delegate: LooseRow {
                                            required property var modelData
                                            required property int index
                                            width: parent.width
                                            file: modelData
                                            fileIndex: index
                                        }
                                    }

                                    // Everything past the eighth, shown when opened.
                                    ExpandableCard {
                                        id: looseMore
                                        width: parent.width
                                        framed: false
                                        calm: app.calmMotion
                                        visible: app.looseFiles.length > 8
                                        title: (app.looseFiles.length - 8) + " more loose file(s)"
                                        content: Column {
                                            width: parent.width
                                            spacing: 0

                                            Repeater {
                                                model: app.looseFiles.slice(8)
                                                delegate: LooseRow {
                                                    required property var modelData
                                                    required property int index
                                                    width: parent.width
                                                    file: modelData
                                                    fileIndex: index + 8
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            PaperCard {
                                width: filesCol.width
                                heading: "Duplicates I spotted"
                                content: Column {
                                    width: parent.width
                                    spacing: 10

                                    Text {
                                        width: parent.width
                                        text: app.duplicateCheckOff
                                            ? "I'm not comparing files, because \u201cNever read file contents\u201d is on in Settings."
                                            : "Files that look the same. I won't delete anything \u2014 setting one aside moves the extra copies to an \u201ceSheep Review\u201d folder."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                        wrapMode: Text.WordWrap
                                    }

                                    Repeater {
                                        model: app.duplicates
                                        delegate: Column {
                                            id: dupRow
                                            required property var modelData
                                            required property int index
                                            width: parent.width
                                            spacing: 3

                                            Item {
                                                width: parent.width
                                                height: 18

                                                Text {
                                                    anchors.left: parent.left
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    text: dupRow.modelData.a
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 13
                                                    font.weight: Font.DemiBold
                                                    color: Theme.ink
                                                }

                                                Text {
                                                    anchors.right: parent.right
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    text: dupRow.modelData.size
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 12
                                                    color: Theme.inkSoft
                                                }
                                            }

                                            Text {
                                                width: parent.width
                                                text: "looks a lot like"
                                                font.family: Theme.fontBody
                                                font.pixelSize: 11
                                                font.italic: true
                                                color: Theme.inkSoft
                                            }

                                            Text {
                                                width: parent.width
                                                text: dupRow.modelData.b
                                                font.family: Theme.fontBody
                                                font.pixelSize: 13
                                                color: Theme.ink
                                                elide: Text.ElideRight
                                            }

                                            Item {
                                                width: parent.width
                                                height: 26

                                                Text {
                                                    anchors.left: parent.left
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    text: "I'll leave it to you."
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 12
                                                    color: Theme.inkSoft
                                                }

                                                Row {
                                                    anchors.right: parent.right
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    spacing: 6

                                                    PaperButton {
                                                        text: "Set aside"
                                                        enabled: !app.scanning
                                                        onClicked: app.setAsideDup(dupRow.index)
                                                    }

                                                    PaperButton {
                                                        text: "Keep both"
                                                        onClicked: app.resolveDup(dupRow.index)
                                                    }
                                                }
                                            }
                                        }
                                    }

                                    Item {
                                        width: parent.width
                                        height: 40
                                        visible: app.duplicates.length === 0

                                        Text {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: app.duplicateCheckOff ? "Duplicate check is off." : "No duplicates. Nice and clean."
                                            font.family: Theme.fontCharacter
                                            font.pixelSize: 14
                                            color: Theme.ink
                                        }
                                    }
                                }
                            }

                            PaperCard {
                                width: filesCol.width
                                heading: "How I decide where things go"
                                content: Text {
                                    width: parent.width
                                    text: "I look at the type of file and where you've put similar ones before. I'll always ask before I move anything \u2014 promise."
                                    font.family: Theme.fontBody
                                    font.pixelSize: 12
                                    color: Theme.inkSoft
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }
                    }

                    // ---- System ----
                    Flickable {
                        anchors.fill: parent
                        visible: app.currentIndex === 3
                        contentWidth: width
                        contentHeight: sysCol.height + 8
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        Column {
                            id: sysCol
                            width: parent.width - 6
                            x: 3
                            spacing: 14

                            PaperCard {
                                width: sysCol.width
                                heading: "How's the machine?"
                                content: Column {
                                    width: parent.width
                                    spacing: 10

                                    Item {
                                        width: parent.width
                                        height: 18

                                        Text {
                                            anchors.left: parent.left
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: "Overall"
                                            font.family: Theme.fontBody
                                            font.pixelSize: 13
                                            font.weight: Font.DemiBold
                                            color: Theme.ink
                                        }

                                        Text {
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: app.healthScore < 0 ? "Not checked yet" : app.healthLabel(app.healthScore)
                                            font.family: Theme.fontBody
                                            font.pixelSize: 13
                                            color: Theme.pastureDeep
                                        }
                                    }

                                    Item {
                                        id: sysHealthBar
                                        width: parent.width
                                        height: 14

                                        Rectangle {
                                            anchors.fill: parent
                                            radius: 7
                                            color: Theme.fleeceShade
                                            border.color: Theme.paperEdge
                                            border.width: 1
                                        }

                                        Rectangle {
                                            x: 1
                                            y: 1
                                            height: 12
                                            radius: 6
                                            color: Theme.pasture
                                            width: app.healthScore < 0 ? 0 : Math.round(app.healthScore / 100 * (sysHealthBar.width - 2))
                                        }
                                    }

                                    Text {
                                        width: parent.width
                                        text: app.healthScore < 0 ? "I haven't had a look at the computer yet."
                                            : app.healthScore >= 80 ? "Your computer's having a fine day. Nothing needs seeing to."
                                            : "A few things could use a look. They're listed under \"Things to know\"."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }

                            PaperCard {
                                width: sysCol.width
                                heading: "Storage"
                                content: Column {
                                    width: parent.width
                                    spacing: 8

                                    Item {
                                        width: parent.width
                                        height: 18
                                        visible: app.storageKnown

                                        Text {
                                            anchors.left: parent.left
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: app.storageKnown ? app.storage.freeText : ""
                                            font.family: Theme.fontBody
                                            font.pixelSize: 13
                                            color: Theme.ink
                                        }

                                        Text {
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: app.storageKnown && app.storage.usedText ? app.storage.usedText : ""
                                            font.family: Theme.fontBody
                                            font.pixelSize: 12
                                            color: Theme.inkSoft
                                        }
                                    }

                                    Item {
                                        id: sysStorBar
                                        width: parent.width
                                        height: 14
                                        visible: app.storageKnown

                                        Rectangle {
                                            anchors.fill: parent
                                            radius: 7
                                            color: Theme.fleeceShade
                                            border.color: Theme.paperEdge
                                            border.width: 1
                                        }

                                        Rectangle {
                                            x: 1
                                            y: 1
                                            height: 12
                                            radius: 6
                                            color: Theme.pasture
                                            width: app.storageKnown ? Math.round((app.storage.usedFraction || 0) * (sysStorBar.width - 2)) : 0
                                        }
                                    }

                                    Text {
                                        width: parent.width
                                        visible: app.storageBreakdown.length === 0
                                        text: app.storageKnown ? "Add a folder to watch and I'll show what's taking up room in it."
                                                               : "I haven't looked at storage yet."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                        wrapMode: Text.WordWrap
                                    }

                                    Repeater {
                                        model: app.storageBreakdown
                                        delegate: Item {
                                            id: sbRow
                                            required property var modelData
                                            width: parent.width
                                            height: 20

                                            Rectangle {
                                                x: 0
                                                y: 6
                                                width: 8
                                                height: 8
                                                radius: 4
                                                color: app.toneColor(sbRow.modelData.tone)
                                            }

                                            Text {
                                                x: 16
                                                y: 2
                                                text: sbRow.modelData.label
                                                font.family: Theme.fontBody
                                                font.pixelSize: 13
                                                color: Theme.ink
                                            }

                                            Text {
                                                anchors.right: parent.right
                                                y: 2
                                                text: sbRow.modelData.value
                                                font.family: Theme.fontBody
                                                font.pixelSize: 13
                                                color: Theme.inkSoft
                                            }
                                        }
                                    }
                                }
                            }

                            PaperCard {
                                width: sysCol.width
                                heading: "Things to know"
                                content: Column {
                                    width: parent.width
                                    spacing: 6

                                    Text {
                                        width: parent.width
                                        visible: app.healthNotes.length === 0
                                        text: "Nothing to report."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                        wrapMode: Text.WordWrap
                                    }

                                    Repeater {
                                        model: app.healthNotes
                                        delegate: Item {
                                            id: hnRow
                                            required property var modelData
                                            width: parent.width
                                            height: Math.max(22, hnText.height + 4)

                                            Rectangle {
                                                x: 0
                                                y: 7
                                                width: 6
                                                height: 6
                                                radius: 3
                                                color: app.toneColor(hnRow.modelData.tone)
                                            }

                                            Text {
                                                id: hnText
                                                x: 16
                                                y: 2
                                                text: hnRow.modelData.text
                                                font.family: Theme.fontBody
                                                font.pixelSize: 13
                                                color: Theme.ink
                                                width: parent.width - 16
                                                wrapMode: Text.Wrap
                                            }
                                        }
                                    }
                                }
                            }

                            PaperCard {
                                width: sysCol.width
                                heading: "Starts with Windows"
                                content: Column {
                                    width: parent.width
                                    spacing: 6

                                    Text {
                                        width: parent.width
                                        text: app.startupApps.length === 0
                                              ? (app.healthScore < 0 ? "I haven't looked yet." : "Nothing is set to start with Windows.")
                                              : "These start when you sign in. I only look; change them in Windows Settings \u2192 Apps \u2192 Startup."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                        wrapMode: Text.WordWrap
                                    }

                                    Repeater {
                                        model: app.startupApps
                                        delegate: ExpandableCard {
                                            id: suRow
                                            required property var modelData
                                            width: parent.width
                                            framed: false
                                            calm: app.calmMotion
                                            title: suRow.modelData.name
                                            subtitle: suRow.modelData.scope === "you" ? "just you" : "everyone"
                                            content: Text {
                                                width: parent.width
                                                text: "Runs: " + (suRow.modelData.command || "")
                                                wrapMode: Text.WrapAnywhere
                                                font.family: Theme.fontBody
                                                font.pixelSize: 12
                                                color: Theme.inkSoft
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // ---- Security ----
                    Flickable {
                        anchors.fill: parent
                        visible: app.currentIndex === 4
                        contentWidth: width
                        contentHeight: secCol.height + 8
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        Column {
                            id: secCol
                            width: parent.width - 6
                            x: 3
                            spacing: 14

                            PaperCard {
                                width: secCol.width
                                content: Row {
                                    width: parent.width
                                    spacing: 10

                                    Item {
                                        width: 30
                                        height: 30
                                        anchors.verticalCenter: parent.verticalCenter

                                        MenuGlyph {
                                            anchors.centerIn: parent
                                            kind: "bell"
                                        }
                                    }

                                    Text {
                                        width: parent.width - 40
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: "I keep a quiet eye out for anything odd. Mostly I find nothing \u2014 here's the short list when I do."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 13
                                        color: Theme.inkSoft
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }

                            PaperCard {
                                width: secCol.width
                                heading: "Caught my eye"
                                content: Column {
                                    width: parent.width
                                    spacing: 10

                                    Repeater {
                                        model: app.flaggedItems
                                        delegate: Column {
                                            id: flRow
                                            required property var modelData
                                            required property int index
                                            width: parent.width
                                            spacing: 4

                                            Item {
                                                width: parent.width
                                                height: 18

                                                Rectangle {
                                                    x: 0
                                                    y: 5
                                                    width: 8
                                                    height: 8
                                                    radius: 4
                                                    color: app.toneColor(flRow.modelData.severity)
                                                }

                                                Text {
                                                    x: 16
                                                    y: 1
                                                    text: flRow.modelData.name
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 13
                                                    font.weight: Font.DemiBold
                                                    color: Theme.ink
                                                }
                                            }

                                            Text {
                                                width: parent.width
                                                text: flRow.modelData.reason
                                                font.family: Theme.fontBody
                                                font.pixelSize: 13
                                                font.weight: Font.DemiBold
                                                color: Theme.roseDeep
                                            }

                                            Text {
                                                width: parent.width
                                                text: flRow.modelData.detail
                                                font.family: Theme.fontBody
                                                font.pixelSize: 12
                                                color: Theme.inkSoft
                                                wrapMode: Text.WordWrap
                                            }

                                            ExpandableCard {
                                                width: parent.width
                                                framed: false
                                                calm: app.calmMotion
                                                title: "Where it is"
                                                content: Text {
                                                    width: parent.width
                                                    text: flRow.modelData.path || ""
                                                    wrapMode: Text.WrapAnywhere
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 12
                                                    color: Theme.ink
                                                }
                                            }

                                            Item {
                                                width: parent.width
                                                height: 26

                                                Text {
                                                    anchors.left: parent.left
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    text: "I won't open or delete it."
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 12
                                                    color: Theme.inkSoft
                                                }

                                                Row {
                                                    anchors.right: parent.right
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    spacing: 6

                                                    PaperButton {
                                                        text: "Set aside"
                                                        onClicked: app.setAsideFlag(flRow.index)
                                                    }

                                                    PaperButton {
                                                        text: "Leave it"
                                                        onClicked: app.dismissFlag(flRow.index)
                                                    }
                                                }
                                            }
                                        }
                                    }

                                    Item {
                                        width: parent.width
                                        height: 150
                                        visible: app.flaggedItems.length === 0

                                        Column {
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            anchors.verticalCenter: parent.verticalCenter
                                            spacing: 10

                                            Item {
                                                width: 120
                                                height: 96
                                                anchors.horizontalCenter: parent.horizontalCenter

                                                SheepCharacter {
                                                    id: secCameo
                                                    anchors.centerIn: parent
                                                    scale: 0.5
                                                    charm: app.charm; paused: !app.visible
                                                }
                                            }

                                            Text {
                                                anchors.horizontalCenter: parent.horizontalCenter
                                                text: "All clear."
                                                font.family: Theme.fontCharacter
                                                font.pixelSize: 16
                                                color: Theme.ink
                                            }

                                            Text {
                                                anchors.horizontalCenter: parent.horizontalCenter
                                                text: "Nothing's caught my eye. I'll keep watching."
                                                font.family: Theme.fontBody
                                                font.pixelSize: 12
                                                color: Theme.inkSoft
                                            }
                                        }
                                    }
                                }
                            }

                            PaperCard {
                                width: secCol.width
                                heading: "What I look for"
                                content: Column {
                                    width: parent.width
                                    spacing: 6

                                    Text {
                                        width: parent.width
                                        text: "I'm not an antivirus. Think of me as a curious neighbour who notices when something seems off."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                        wrapMode: Text.WordWrap
                                    }

                                    Repeater {
                                        model: app.lookFor
                                        delegate: Item {
                                            id: lfRow
                                            required property var modelData
                                            width: parent.width
                                            height: 20

                                            Rectangle {
                                                x: 0
                                                y: 7
                                                width: 6
                                                height: 6
                                                radius: 3
                                                color: Theme.slate
                                            }

                                            Text {
                                                x: 16
                                                y: 2
                                                text: lfRow.modelData
                                                font.family: Theme.fontBody
                                                font.pixelSize: 13
                                                color: Theme.ink
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // ---- Activity ----
                    Flickable {
                        anchors.fill: parent
                        visible: app.currentIndex === 5
                        contentWidth: width
                        contentHeight: Math.max(actCol.height, emptyAct.height) + 24
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        Item {
                            id: actWrap
                            width: parent.width
                            height: parent.height

                            Column {
                                id: actCol
                                width: parent.width - 6
                                x: 3
                                spacing: 14
                                visible: app.activityLog.length > 0

                                PaperCard {
                                    width: actCol.width
                                    heading: "While you were away"
                                    visible: app.activitySummary.length > 0
                                    content: Column {
                                        width: parent.width
                                        spacing: 6

                                        Text {
                                            width: parent.width
                                            text: "In the last day:"
                                            font.family: Theme.fontBody
                                            font.pixelSize: 12
                                            color: Theme.inkSoft
                                        }

                                        Repeater {
                                            model: app.activitySummary
                                            delegate: Item {
                                                id: asumRow
                                                required property var modelData
                                                width: parent.width
                                                height: 20

                                                Rectangle {
                                                    x: 0
                                                    y: 7
                                                    width: 6
                                                    height: 6
                                                    radius: 3
                                                    color: Theme.pasture
                                                }

                                                Text {
                                                    x: 16
                                                    y: 2
                                                    text: asumRow.modelData
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 13
                                                    color: Theme.ink
                                                }
                                            }
                                        }
                                    }
                                }

                                PaperCard {
                                    width: actCol.width
                                    heading: "Today's doings"
                                    content: Column {
                                        width: parent.width
                                        spacing: 4

                                        Repeater {
                                            model: app.activityLog
                                            delegate: Item {
                                                id: alRow
                                                required property var modelData
                                                required property int index
                                                width: parent.width
                                                // Clicking the text opens the entry to show the whole line.
                                                property bool open: false
                                                height: alRow.open ? Math.max(30, alText.height + 10) : 30
                                                Accessible.role: Accessible.Button
                                                Accessible.name: alRow.modelData.text
                                                Accessible.onPressAction: alRow.open = !alRow.open

                                                Rectangle {
                                                    x: 0
                                                    y: 10
                                                    width: 8
                                                    height: 8
                                                    radius: 4
                                                    color: app.kindColor(alRow.modelData.kind)
                                                }

                                                Text {
                                                    x: 16
                                                    y: 6
                                                    width: 96
                                                    text: alRow.modelData.time
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 12
                                                    color: Theme.inkSoft
                                                }

                                                Text {
                                                    id: alText
                                                    x: 116
                                                    y: 5
                                                    width: parent.width - 210
                                                    text: alRow.modelData.text
                                                    font.family: Theme.fontBody
                                                    font.pixelSize: 13
                                                    color: alRow.modelData.undone ? Theme.inkSoft : Theme.ink
                                                    font.strikeout: alRow.modelData.undone
                                                    elide: alRow.open ? Text.ElideNone : Text.ElideRight
                                                    wrapMode: alRow.open ? Text.WrapAnywhere : Text.NoWrap

                                                    MouseArea {
                                                        anchors.fill: parent
                                                        cursorShape: Qt.PointingHandCursor
                                                        onClicked: alRow.open = !alRow.open
                                                    }
                                                }

                                                PaperButton {
                                                    anchors.right: parent.right
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    text: alRow.modelData.undone ? "Redo" : "Undo"
                                                    enabled: alRow.modelData.canUndo === true
                                                    onClicked: app.undoAction(alRow.modelData.id)
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            Column {
                                id: emptyAct
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 12
                                visible: app.activityLog.length === 0

                                Item {
                                    width: 150
                                    height: 120
                                    anchors.horizontalCenter: parent.horizontalCenter

                                    SheepCharacter {
                                        id: actCameo
                                        anchors.centerIn: parent
                                        scale: 0.5
                                        charm: app.charm; paused: !app.visible
                                        Component.onCompleted: actCameo.sleep()
                                    }
                                }

                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: "Nothing's happened yet today."
                                    font.family: Theme.fontCharacter
                                    font.pixelSize: 15
                                    color: Theme.ink
                                }

                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: "I'll write it down as soon as I do something."
                                    font.family: Theme.fontBody
                                    font.pixelSize: 12
                                    color: Theme.inkSoft
                                }
                            }
                        }
                    }

                    // ---- Settings ----
                    Flickable {
                        anchors.fill: parent
                        visible: app.currentIndex === 6
                        contentWidth: width
                        contentHeight: setCol.height + 8
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds

                        Column {
                            id: setCol
                            width: parent.width - 6
                            x: 3
                            spacing: 14

                            PaperCard {
                                width: setCol.width
                                heading: "Sheep behaviour"
                                content: Column {
                                    width: parent.width
                                    spacing: 12

                                    Item {
                                        width: parent.width
                                        height: 30
                                        Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "Let the sheep wander"; font.family: Theme.fontBody; font.pixelSize: 13; color: Theme.ink }
                                        PaperToggle { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; checked: app.settingValue("wander", true); onToggled: (value) => app.putSetting("wander", value) }
                                    }
                                    Item {
                                        width: parent.width
                                        height: 30
                                        Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "Sleep when the computer is idle"; font.family: Theme.fontBody; font.pixelSize: 13; color: Theme.ink }
                                        PaperToggle { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; checked: app.settingValue("sleep_when_idle", true); onToggled: (value) => app.putSetting("sleep_when_idle", value) }
                                    }
                                    Item {
                                        width: parent.width
                                        height: 30
                                        Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "React when I click it"; font.family: Theme.fontBody; font.pixelSize: 13; color: Theme.ink }
                                        PaperToggle { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; checked: app.settingValue("react_to_clicks", true); onToggled: (value) => app.putSetting("react_to_clicks", value) }
                                    }
                                    Item {
                                        width: parent.width
                                        height: 30
                                        Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "Sit down when a panel opens"; font.family: Theme.fontBody; font.pixelSize: 13; color: Theme.ink }
                                        PaperToggle { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; checked: app.settingValue("sit_when_panel_opens", false); onToggled: (value) => app.putSetting("sit_when_panel_opens", value) }
                                    }
                                }
                            }

                            PaperCard {
                                width: setCol.width
                                heading: "Animation frequency"
                                content: Column {
                                    width: parent.width
                                    spacing: 14

                                    Text {
                                        width: parent.width
                                        text: "How lively the sheep's little movements are."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                        wrapMode: Text.WordWrap
                                    }

                                    StitchedSlider {
                                        width: parent.width
                                        stops: ["Calm", "Easy", "Lively"]
                                        currentIndex: app.settingValue("animation_frequency", 1)
                                        onSelected: (index) => app.putSetting("animation_frequency", index)
                                    }

                                    Item {
                                        width: parent.width
                                        height: 30
                                        Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "Blinking"; font.family: Theme.fontBody; font.pixelSize: 13; color: Theme.ink }
                                        PaperToggle { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; checked: app.settingValue("blinking", true); onToggled: (value) => app.putSetting("blinking", value) }
                                    }
                                }
                            }

                            PaperCard {
                                width: setCol.width
                                heading: "Desktop movement"
                                content: Column {
                                    width: parent.width
                                    spacing: 14

                                    StitchedSlider {
                                        width: parent.width
                                        stops: ["Stays put", "Strolls", "Roams"]
                                        currentIndex: app.settingValue("movement", 1)
                                        onSelected: (index) => app.putSetting("movement", index)
                                    }

                                    Item {
                                        width: parent.width
                                        height: 30
                                        Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "Step aside during fullscreen apps"; font.family: Theme.fontBody; font.pixelSize: 13; color: Theme.ink }
                                        PaperToggle { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; checked: app.settingValue("step_aside_fullscreen", true); onToggled: (value) => app.putSetting("step_aside_fullscreen", value) }
                                    }
                                }
                            }

                            PaperCard {
                                width: setCol.width
                                heading: "Learning"
                                content: Column {
                                    width: parent.width
                                    spacing: 12

                                    Item {
                                        width: parent.width
                                        height: 30
                                        Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "Learn from my file moves"; font.family: Theme.fontBody; font.pixelSize: 13; color: Theme.ink }
                                        PaperToggle { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; checked: app.settingValue("learn_from_moves", true); onToggled: (value) => app.putSetting("learn_from_moves", value) }
                                    }
                                    Item {
                                        width: parent.width
                                        height: 30
                                        Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "Suggest where things should go"; font.family: Theme.fontBody; font.pixelSize: 13; color: Theme.ink }
                                        PaperToggle { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; checked: app.settingValue("suggest_destinations", true); onToggled: (value) => app.putSetting("suggest_destinations", value) }
                                    }
                                    Item {
                                        width: parent.width
                                        height: 30
                                        Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "Always ask before acting"; font.family: Theme.fontBody; font.pixelSize: 13; color: Theme.ink }
                                        PaperToggle { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; checked: app.settingValue("always_ask", true); onToggled: (value) => app.putSetting("always_ask", value) }
                                    }

                                    PaperButton {
                                        text: "Forget everything I've learned"
                                        onClicked: app.forgetAllPatterns()
                                    }
                                }
                            }

                            PaperCard {
                                width: setCol.width
                                heading: "Notifications"
                                content: Column {
                                    width: parent.width
                                    spacing: 14

                                    Item {
                                        width: parent.width
                                        height: 30
                                        Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "Speech bubbles"; font.family: Theme.fontBody; font.pixelSize: 13; color: Theme.ink }
                                        PaperToggle { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; checked: app.settingValue("speech_bubbles", true); onToggled: (value) => app.putSetting("speech_bubbles", value) }
                                    }
                                    Item {
                                        width: parent.width
                                        height: 30
                                        Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "Sounds"; font.family: Theme.fontBody; font.pixelSize: 13; color: Theme.ink }
                                        PaperToggle { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; checked: app.settingValue("sounds", false); onToggled: (value) => app.putSetting("sounds", value) }
                                    }
                                    Item {
                                        width: parent.width
                                        height: 30
                                        Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "Quiet hours (22:00 \u2013 07:00)"; font.family: Theme.fontBody; font.pixelSize: 13; color: Theme.ink }
                                        PaperToggle { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; checked: app.settingValue("quiet_hours", true); onToggled: (value) => app.putSetting("quiet_hours", value) }
                                    }

                                    Text {
                                        width: parent.width
                                        text: "How chatty should I be?"
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                    }

                                    StitchedSlider {
                                        width: parent.width
                                        stops: ["Seldom", "Sometimes", "Often"]
                                        currentIndex: app.settingValue("chatter", 1)
                                        onSelected: (index) => app.putSetting("chatter", index)
                                    }
                                }
                            }

                            PaperCard {
                                width: setCol.width
                                heading: "Privacy"
                                content: Column {
                                    width: parent.width
                                    spacing: 12

                                    Item {
                                        width: parent.width
                                        height: 30
                                        Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "Keep everything on this machine"; font.family: Theme.fontBody; font.pixelSize: 13; color: Theme.ink }
                                        PaperToggle { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; checked: app.settingValue("keep_local", true); onToggled: (value) => app.putSetting("keep_local", value) }
                                    }
                                    Item {
                                        width: parent.width
                                        height: 30
                                        Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "Never read file contents"; font.family: Theme.fontBody; font.pixelSize: 13; color: Theme.ink }
                                        PaperToggle { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; checked: app.settingValue("never_read_contents", true); onToggled: (value) => app.putSetting("never_read_contents", value) }
                                    }
                                    Item {
                                        width: parent.width
                                        height: 30
                                        Text { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; text: "Forget patterns after 30 days"; font.family: Theme.fontBody; font.pixelSize: 13; color: Theme.ink }
                                        PaperToggle { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; checked: app.settingValue("forget_after_30_days", false); onToggled: (value) => app.putSetting("forget_after_30_days", value) }
                                    }

                                    PaperButton {
                                        text: "Forget everything"
                                        onClicked: app.forgetAllPatterns()
                                    }
                                }
                            }

                            PaperCard {
                                width: setCol.width
                                heading: "Dancing"
                                content: Column {
                                    width: parent.width
                                    spacing: 10

                                    Item {
                                        width: parent.width
                                        height: 30

                                        Text {
                                            anchors.left: parent.left
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: "Dance to what's playing"
                                            font.family: Theme.fontBody
                                            font.pixelSize: 13
                                            color: Theme.ink
                                        }

                                        PaperToggle {
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            checked: app.musicOn
                                            onToggled: (value) => app.musicToggled(value)
                                        }
                                    }

                                    Text {
                                        width: parent.width
                                        text: "Off unless you turn it on. I listen to the sound your computer is playing, only for its beat and loudness. Nothing is recorded or saved, and I never use the microphone."
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }
                            PaperCard {
                                width: setCol.width
                                heading: "Appearance"
                                content: Column {
                                    width: parent.width
                                    spacing: 14

                                    Item {
                                        width: parent.width
                                        height: 20

                                        Text {
                                            anchors.left: parent.left
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: "Collar charm"
                                            font.family: Theme.fontBody
                                            font.pixelSize: 13
                                            color: Theme.ink
                                        }

                                        Row {
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            spacing: 6

                                            Text {
                                                text: app.charmLabel(app.charm)
                                                font.family: Theme.fontBody
                                                font.pixelSize: 12
                                                font.weight: Font.DemiBold
                                                color: app.charmColor(app.charm)
                                                anchors.verticalCenter: parent.verticalCenter
                                            }

                                            Rectangle {
                                                width: 12
                                                height: 12
                                                radius: 6
                                                color: app.charmColor(app.charm)
                                                anchors.verticalCenter: parent.verticalCenter
                                            }
                                        }
                                    }

                                    StitchedSlider {
                                        id: charmSlider
                                        width: parent.width
                                        stops: ["Observe", "Suggest", "Approve", "Automate"]
                                        currentIndex: Math.max(0, ["observe", "suggest", "approve", "automate"].indexOf(app.charm))
                                        onSelected: (index) => app.charmPicked(["observe", "suggest", "approve", "automate"][index])
                                    }

                                    Text {
                                        width: parent.width
                                        text: "Character size"
                                        font.family: Theme.fontBody
                                        font.pixelSize: 12
                                        color: Theme.inkSoft
                                    }

                                    StitchedSlider {
                                        width: parent.width
                                        stops: ["Small", "Cosy", "Big"]
                                        currentIndex: app.settingValue("character_size", 1)
                                        onSelected: (index) => app.putSetting("character_size", index)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // footer
        Item {
            id: footer
            anchors.left: frame.left
            anchors.right: frame.right
            anchors.bottom: frame.bottom
            height: 36

            Rectangle {
                anchors.top: parent.top
                width: parent.width
                height: 1
                color: Theme.paperEdge
            }

            // Stitched resize grip (frameless window).
            Item {
                id: grip
                width: 26
                height: 26
                anchors.right: parent.right
                anchors.rightMargin: 6
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 4

                Repeater {
                    model: [
                        { px: 18, py: 18 }, { px: 12, py: 18 }, { px: 18, py: 12 },
                        { px: 6, py: 18 }, { px: 12, py: 12 }, { px: 18, py: 6 }
                    ]
                    delegate: Rectangle {
                        id: gripDot
                        required property var modelData
                        x: gripDot.modelData.px
                        y: gripDot.modelData.py
                        width: 3
                        height: 3
                        radius: 1.5
                        color: Theme.inkSoft
                        opacity: 0.5
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.SizeFDiagCursor
                    onPressed: app.startSystemResize(Qt.RightEdge | Qt.BottomEdge)
                }
            }

            Row {
                anchors.left: parent.left
                anchors.leftMargin: 20
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8

                Rectangle {
                    width: 8
                    height: 8
                    radius: 4
                    color: Theme.pasture
                    anchors.verticalCenter: parent.verticalCenter
                }

                Text {
                    text: app.statusMessages[app.currentIndex]
                    font.family: Theme.fontBody
                    font.pixelSize: 12
                    color: Theme.inkSoft
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }
    }
}
