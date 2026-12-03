import QtQuick
import QtQuick.Dialogs
import "."

// Inline editor for one learned rule: a file type field, a folder picker,
// Save and Cancel. It only collects the values; the backend checks them
// (type 1-20 letters or digits, folder inside a watched folder, not the
// review folder) and says why if it refuses.
Column {
    id: editor

    property string fileType: ""
    property string folder: ""     // the chosen destination, a path or file: URL
    property string message: ""    // the backend's reason, when a save fails
    signal saveRequested(string fileType, string folder)
    signal cancelled()

    // Called by the owner before showing the editor.
    function begin(type, destination) {
        editor.fileType = type || ""
        editor.folder = destination || ""
        editor.message = ""
        typeInput.text = editor.fileType
    }
    function save() { editor.saveRequested(typeInput.text, editor.folder) }

    spacing: 6

    FolderDialog {
        id: picker
        title: "Where do these files go?"
        currentFolder: editor.folder.length > 0 && editor.folder.indexOf("file:") !== 0
                       ? "file:///" + editor.folder.replace(/^\/+/, "") : editor.folder
        onAccepted: editor.folder = picker.selectedFolder.toString()
    }

    Row {
        spacing: 8

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "Type ."
            font.family: Theme.fontBody
            font.pixelSize: 12
            color: Theme.inkSoft
        }

        Rectangle {
            width: 90
            height: 28
            radius: 6
            color: Theme.paper
            border.color: Theme.ink
            border.width: Theme.hairline

            TextInput {
                id: typeInput
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                verticalAlignment: TextInput.AlignVCenter
                maximumLength: 24
                selectByMouse: true
                font.family: Theme.fontBody
                font.pixelSize: 13
                color: Theme.ink
                Accessible.name: "File type"
                onAccepted: editor.save()
            }
        }

        PaperButton {
            text: "Choose folder\u2026"
            onClicked: picker.open()
        }
    }

    Text {
        width: editor.width
        text: "Goes to: " + (editor.folder.length > 0 ? decodeURIComponent(editor.folder.replace(/^file:\/{3}/, "")) : "(pick a folder)")
        font.family: Theme.fontBody
        font.pixelSize: 12
        color: Theme.ink
        elide: Text.ElideMiddle
    }

    Text {
        width: editor.width
        visible: editor.message.length > 0
        text: editor.message
        font.family: Theme.fontBody
        font.pixelSize: 12
        color: Theme.roseDeep
        wrapMode: Text.WordWrap
    }

    Row {
        spacing: 6

        PaperButton {
            text: "Save"
            primary: true
            onClicked: editor.save()
        }

        PaperButton {
            text: "Cancel"
            onClicked: editor.cancelled()
        }
    }
}
