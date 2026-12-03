pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Dialogs
import "components"

// The Notebook — where you teach the sheep your habits.
Window {
    id: notebook

    width: 640
    height: 520
    title: "The Notebook"
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"

    signal wantsClose()

    // Picks a folder to watch. The backend checks it (no drive roots, system
    // folders or links) and says why if it refuses.
    FolderDialog {
        id: folderPicker
        title: "Pick a folder for me to look after"
        onAccepted: if (notebook.store) notebook.store.addWatchedFolder(folderPicker.selectedFolder.toString().replace(/^file:\/{3}/, ""))
    }

    // The permission level, set by the pet window from the backend. Choosing
    // a level reports it with charmPicked(); this window never sets it itself.
    property string charm: "observe"
    signal charmPicked(string level)

    // Data from the C++ Backend, passed in by the pet window as `store`. Without
    // it the lists are empty and the pages show their empty states.
    property var store: null
    readonly property var watchedFolders: notebook.store ? notebook.store.watchedFolders : []

    property var permissions: [
        { name: "Observe", glyph: "help", line: "Watch and learn. Change nothing.",
          example: "Right now: I only take notes." },
        { name: "Suggest", glyph: "note", line: "Offer a plan, then wait for you.",
          example: "\u201CMove these 12 screenshots?\u201D" },
        { name: "Approve", glyph: "bell", line: "Ask before every single move.",
          example: "A yes for each action." },
        { name: "Automate", glyph: "activity", line: "Act on patterns you've approved.",
          example: "\u201CYou always file these.\u201D" }
    ]

    // The learned patterns, in the words this page uses.
    readonly property var learned: (notebook.store ? notebook.store.learnedPatterns : []).map(function (p) {
        return {
            id: p.id,
            pattern: p.from,
            destination: p.to,
            type: p.type || p.from,
            destinationPath: p.destination || "",
            confidence: p.confidence >= 0.75 ? "fairly sure" : p.confidence >= 0.5 ? "pretty sure" : "not sure yet"
        }
    })

    // The pattern whose rule is being edited, or -1.
    property int editingId: -1
    function savePatternRule(id, type, folder) {
        return notebook.store ? notebook.store.setPatternRule(id, type, folder) : false
    }

    // Settings, stored by the backend (core/UiSettings). Without it, changes
    // last for the session only. Fallbacks are the values shown before
    // settings were stored, and match the C++ defaults.
    property var localSettings: ({})
    function settingValue(key, fallback) {
        var s = notebook.store ? notebook.store.settings : notebook.localSettings
        return (s && s[key] !== undefined) ? s[key] : fallback
    }
    function putSetting(key, value) {
        if (notebook.store) {
            notebook.store.setSetting(key, value)
        } else {
            const m = Object.assign({}, notebook.localSettings)
            m[key] = value
            notebook.localSettings = m
        }
    }

    function pageSubtitle(i) {
        return [
            "Folders I keep an eye on.",
            "How much I'm allowed to do on my own.",
            "How I behave when you're not looking.",
            "Preferences I've picked up from your habits.",
            "Who I am, and what I keep to myself."
        ][i]
    }

    PaperPanel {
        anchors.fill: parent
        title: "The Notebook"
        subtitle: notebook.pageSubtitle(tabs.currentIndex)
        footer: "Everything here is yours to change."
        onCloseRequested: notebook.wantsClose()

        content: Item {
            anchors.fill: parent

            NotebookTabs {
                id: tabs
                anchors.left: parent.left
                anchors.leftMargin: Theme.space6
                anchors.top: parent.top
                model: [
                    { label: "The Fold", icon: "folder" },
                    { label: "The Bell", icon: "bell" },
                    { label: "Temperament", icon: "heart" },
                    { label: "What I've learned", icon: "note" },
                    { label: "About", icon: "info" }
                ]
                onSelected: (index) => tabs.currentIndex = index
            }

            Item {
                id: pageArea
                anchors.left: tabs.right
                anchors.leftMargin: Theme.space6
                anchors.right: parent.right
                anchors.rightMargin: Theme.space6
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                clip: true

                // 0 — The Fold
                Column {
                    anchors.fill: parent
                    visible: tabs.currentIndex === 0
                    spacing: Theme.space3

                    Text {
                        width: parent.width
                        text: "I only look where you point me. Add a folder and I'll learn its shape."
                        wrapMode: Text.WordWrap
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.bodySize
                        color: Theme.inkSoft
                    }

                    Text {
                        width: parent.width
                        visible: notebook.watchedFolders.length === 0
                        text: "No folders yet. I won't look anywhere until you add one."
                        wrapMode: Text.WordWrap
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.smallSize
                        color: Theme.inkSoft
                    }

                    Repeater {
                        model: notebook.watchedFolders

                        delegate: PaperCard {
                            id: foldCard
                            required property var modelData

                            width: pageArea.width
                            heading: ""

                            content: Row {
                                width: parent.width
                                spacing: Theme.space3

                                MenuGlyph {
                                    anchors.verticalCenter: parent.verticalCenter
                                    kind: "folder"
                                }

                                Column {
                                    width: parent.width - 200
                                    spacing: 1

                                    Text {
                                        width: parent.width
                                        text: foldCard.modelData.path
                                        elide: Text.ElideMiddle
                                        font.family: Theme.fontBody
                                        font.pixelSize: Theme.bodySize
                                        color: Theme.ink
                                    }

                                    Text {
                                        width: parent.width
                                        text: foldCard.modelData.note
                                        elide: Text.ElideRight
                                        font.family: Theme.fontBody
                                        font.pixelSize: Theme.smallSize
                                        color: Theme.inkSoft
                                    }
                                }

                                Item {
                                    width: parent.width - 200 - 96
                                    height: 1
                                }

                                PaperButton {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "Remove"
                                    onClicked: if (notebook.store) notebook.store.removeWatchedFolder(foldCard.modelData.path)
                                }
                            }
                        }
                    }

                    Row {
                        spacing: Theme.space2

                        PaperButton {
                            text: "Add a folder"
                            primary: true
                            enabled: notebook.store !== null
                            onClicked: folderPicker.open()
                        }

                        PaperButton {
                            text: "Reveal in Explorer"
                        }
                    }
                }

                // 1 — The Bell
                Column {
                    anchors.fill: parent
                    visible: tabs.currentIndex === 1
                    spacing: Theme.space3

                    Text {
                        width: parent.width
                        text: "Widening this is a deliberate choice, never a default."
                        wrapMode: Text.WordWrap
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.bodySize
                        color: Theme.inkSoft
                    }

                    Repeater {
                        model: notebook.permissions

                        delegate: Rectangle {
                            id: permCard
                            required property var modelData
                            readonly property bool isCurrent: permCard.modelData.name.toLowerCase() === notebook.charm

                            width: pageArea.width
                            height: 66
                            radius: 12
                            color: Theme.paper
                            border.color: permCard.isCurrent ? Theme.ink : Theme.paperEdge
                            border.width: Theme.hairline

                            Rectangle {
                                visible: permCard.isCurrent
                                anchors.left: parent.left
                                anchors.top: parent.top
                                anchors.bottom: parent.bottom
                                anchors.margins: 6
                                width: 4
                                radius: 2
                                color: Theme.pastureDeep
                            }

                            MenuGlyph {
                                id: permIcon
                                x: Theme.space4 + 6
                                anchors.verticalCenter: parent.verticalCenter
                                kind: permCard.modelData.glyph
                            }

                            Column {
                                x: 56
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width - 200
                                spacing: 1

                                Row {
                                    spacing: Theme.space2

                                    Text {
                                        text: permCard.modelData.name
                                        font.family: Theme.fontBody
                                        font.pixelSize: Theme.bodySize
                                        font.weight: Font.DemiBold
                                        color: Theme.ink
                                    }

                                    Rectangle {
                                        visible: permCard.isCurrent
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: hereText.width + Theme.space2
                                        height: hereText.height + 2
                                        radius: height / 2
                                        color: Theme.pasture

                                        Text {
                                            id: hereText
                                            anchors.centerIn: parent
                                            text: "you're here"
                                            font.family: Theme.fontBody
                                            font.pixelSize: Theme.smallSize - 2
                                            color: Theme.ink
                                        }
                                    }
                                }

                                Text {
                                    width: parent.width
                                    text: permCard.modelData.line
                                    elide: Text.ElideRight
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.smallSize + 1
                                    color: Theme.ink
                                }

                                Text {
                                    width: parent.width
                                    text: permCard.modelData.example
                                    elide: Text.ElideRight
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.smallSize
                                    color: Theme.inkSoft
                                }
                            }

                            PaperButton {
                                anchors.right: parent.right
                                anchors.rightMargin: Theme.space4
                                anchors.verticalCenter: parent.verticalCenter
                                text: permCard.isCurrent ? "Chosen" : "Choose"
                                primary: permCard.isCurrent
                                onClicked: notebook.charmPicked(permCard.modelData.name.toLowerCase())
                            }
                        }
                    }
                }

                // 2 — Temperament
                Column {
                    anchors.fill: parent
                    visible: tabs.currentIndex === 2
                    spacing: Theme.space4

                    Column {
                        width: parent.width
                        spacing: Theme.space1

                        Text {
                            text: "Chatter"
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.bodySize
                            font.weight: Font.DemiBold
                            color: Theme.ink
                        }

                        StitchedSlider {
                            width: parent.width
                            stops: ["Seldom", "Sometimes", "Often"]
                            currentIndex: notebook.settingValue("chatter", 1)
                            onSelected: (index) => notebook.putSetting("chatter", index)
                        }
                    }

                    Column {
                        width: parent.width
                        spacing: Theme.space3

                        Row {
                            width: parent.width
                            spacing: Theme.space3

                            Column {
                                width: parent.width - 70
                                spacing: 1

                                Text {
                                    text: "Quiet hours"
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.bodySize
                                    color: Theme.ink
                                }

                                Text {
                                    text: "22:00 \u2013 07:00, no bubbles or sounds."
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.smallSize
                                    color: Theme.inkSoft
                                }
                            }

                            PaperToggle {
                                anchors.verticalCenter: parent.verticalCenter
                                checked: notebook.settingValue("quiet_hours", true)
                                onToggled: (value) => notebook.putSetting("quiet_hours", value)
                            }
                        }

                        Row {
                            width: parent.width
                            spacing: Theme.space3

                            Column {
                                width: parent.width - 70
                                spacing: 1

                                Text {
                                    text: "Sound"
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.bodySize
                                    color: Theme.ink
                                }

                                Text {
                                    text: "A soft chime when I finish a task."
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.smallSize
                                    color: Theme.inkSoft
                                }
                            }

                            PaperToggle {
                                anchors.verticalCenter: parent.verticalCenter
                                checked: notebook.settingValue("sounds", false)
                                onToggled: (value) => notebook.putSetting("sounds", value)
                            }
                        }

                        Row {
                            width: parent.width
                            spacing: Theme.space3

                            Column {
                                width: parent.width - 70
                                spacing: 1

                                Text {
                                    text: "Calm motion"
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.bodySize
                                    color: Theme.ink
                                }

                                Text {
                                    text: "Less hopping and wandering."
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.smallSize
                                    color: Theme.inkSoft
                                }
                            }

                            PaperToggle {
                                anchors.verticalCenter: parent.verticalCenter
                                checked: notebook.settingValue("calm_motion", false)
                                onToggled: (value) => notebook.putSetting("calm_motion", value)
                            }
                        }

                        Row {
                            width: parent.width
                            spacing: Theme.space3

                            Column {
                                width: parent.width - 70
                                spacing: 1

                                Text {
                                    text: "Step aside during fullscreen"
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.bodySize
                                    color: Theme.ink
                                }

                                Text {
                                    text: "Hide while games and videos run."
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.smallSize
                                    color: Theme.inkSoft
                                }
                            }

                            PaperToggle {
                                anchors.verticalCenter: parent.verticalCenter
                                checked: notebook.settingValue("step_aside_fullscreen", true)
                                onToggled: (value) => notebook.putSetting("step_aside_fullscreen", value)
                            }
                        }
                    }
                }

                // 3 — What I've learned
                Column {
                    anchors.fill: parent
                    visible: tabs.currentIndex === 3
                    spacing: Theme.space3

                    Text {
                        width: parent.width
                        text: "Rules I guessed from watching you. Correct me any time."
                        wrapMode: Text.WordWrap
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.bodySize
                        color: Theme.inkSoft
                    }

                    Text {
                        width: parent.width
                        visible: notebook.learned.length === 0
                        text: "Nothing learned yet. I'll write things down as I notice them."
                        wrapMode: Text.WordWrap
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.smallSize
                        color: Theme.inkSoft
                    }

                    Repeater {
                        model: notebook.learned

                        delegate: PaperCard {
                            id: learnCard
                            required property var modelData

                            width: pageArea.width

                            content: Column {
                                width: parent.width
                                spacing: Theme.space1

                                Text {
                                    width: parent.width
                                    text: learnCard.modelData.pattern + "  \u2192  " + learnCard.modelData.destination
                                    elide: Text.ElideRight
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.bodySize
                                    color: Theme.ink
                                }

                                Text {
                                    text: "I'm " + learnCard.modelData.confidence + " about this one."
                                    font.family: Theme.fontBody
                                    font.pixelSize: Theme.smallSize
                                    color: Theme.inkSoft
                                }

                                Row {
                                    spacing: Theme.space2
                                    visible: notebook.editingId !== learnCard.modelData.id

                                    PaperButton {
                                        text: "Edit"
                                        onClicked: {
                                            notebook.editingId = learnCard.modelData.id
                                            nbEditor.begin(learnCard.modelData.type, learnCard.modelData.destinationPath)
                                        }
                                    }

                                    PaperButton {
                                        text: "Forget"
                                        onClicked: if (notebook.store) notebook.store.forgetPattern(learnCard.modelData.id)
                                    }
                                }

                                PatternRuleEditor {
                                    id: nbEditor
                                    width: parent.width
                                    visible: notebook.editingId === learnCard.modelData.id
                                    onSaveRequested: (type, folder) => {
                                        if (notebook.savePatternRule(learnCard.modelData.id, type, folder))
                                            notebook.editingId = -1
                                        else
                                            nbEditor.message = notebook.store ? notebook.store.learningMessage : ""
                                    }
                                    onCancelled: notebook.editingId = -1
                                }
                            }
                        }
                    }

                    PaperButton {
                        text: "Forget everything"
                        onClicked: if (notebook.store) notebook.store.forgetEverything()
                    }
                }

                // 4 — About
                Column {
                    anchors.fill: parent
                    visible: tabs.currentIndex === 4
                    spacing: Theme.space4

                    Column {
                        width: parent.width
                        spacing: Theme.space1

                        Text {
                            text: "You call me"
                            font.family: Theme.fontBody
                            font.pixelSize: Theme.smallSize
                            color: Theme.inkSoft
                        }

                        Rectangle {
                            width: 220
                            height: 34
                            radius: 8
                            color: Theme.paper
                            border.color: Theme.ink
                            border.width: Theme.hairline

                            TextInput {
                                id: nameInput
                                anchors.fill: parent
                                anchors.leftMargin: Theme.space3
                                anchors.rightMargin: Theme.space3
                                verticalAlignment: TextInput.AlignVCenter
                                text: notebook.settingValue("sheep_name", "Shepard")
                                maximumLength: 40
                                onEditingFinished: {
                                    notebook.putSetting("sheep_name", nameInput.text)
                                    // An empty or invalid name is refused; show the stored one.
                                    nameInput.text = Qt.binding(function () {
                                        return notebook.settingValue("sheep_name", "Shepard")
                                    })
                                }
                                selectByMouse: true
                                font.family: Theme.fontBody
                                font.pixelSize: Theme.bodySize
                                color: Theme.ink
                            }
                        }
                    }

                    Text {
                        width: parent.width
                        text: "I keep my notes on this machine. I don't send your files, "
                            + "your folders, or your habits anywhere. When you tell me to "
                            + "forget, I forget for good."
                        wrapMode: Text.WordWrap
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.bodySize
                        color: Theme.ink
                    }

                    Text {
                        width: parent.width
                        text: "Version 0.1 \u00B7 Licences"
                        font.family: Theme.fontBody
                        font.pixelSize: Theme.smallSize
                        color: Theme.inkSoft
                    }

                    Row {
                        spacing: Theme.space2

                        PaperButton {
                            text: "Send feedback"
                        }

                        PaperButton {
                            text: "Quit"
                            onClicked: Qt.quit()
                        }
                    }
                }
            }
        }
    }
}
