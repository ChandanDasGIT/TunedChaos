pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Saved tab: your own library of YouTube songs, no account needed. Paste a
// video link to save the song, or a playlist link to save the playlist (kept
// apart from the rest; tap it to open it). A song plays its list from there.
Item {
    id: root

    property string removeId: ""

    ConfirmDialog {
        id: removeDialog
        confirmText: qsTr("Remove")
        onConfirmed: YouTubeController.removeSavedPlaylist(root.removeId)
    }

    function askRemove(id, title) {
        root.removeId = id
        removeDialog.ask(qsTr("Remove “%1”?").arg(title),
                         qsTr("The playlist is removed from Saved. You can paste its link again any time."))
    }

    // A saved playlist: tap to open it
    component SavedPlaylistRow: Rectangle {
        id: row

        required property var playlist
        readonly property bool showButtons: !Theme.touchOnly && hover.hovered

        implicitHeight: 60
        radius: Theme.radius
        color: hover.hovered ? Theme.hover : "transparent"

        Behavior on color { ColorAnimation { duration: Theme.animFast } }

        HoverHandler {
            id: hover
        }

        TapHandler {
            onTapped: YouTubeController.openSavedPlaylist(row.playlist.id)
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            spacing: Theme.padding

            YtThumbnail {
                Layout.preferredWidth: 44
                Layout.preferredHeight: 44
                source: row.playlist.thumbnail || ""
                iconName: "listMusic"
                hue: (row.playlist.title || "").length % 10 / 10
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Label {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    text: row.playlist.title
                    color: Theme.text
                    font.pixelSize: Theme.fontSize
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                Label {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    text: row.playlist.count === 1 ? qsTr("Playlist  ·  1 song")
                                                   : qsTr("Playlist  ·  %1 songs").arg(row.playlist.count)
                    color: Theme.textMuted
                    font.pixelSize: Theme.fontSizeSmall
                    elide: Text.ElideRight
                }
            }

            Row {
                spacing: 2
                opacity: row.showButtons || Theme.touchOnly ? 1 : 0
                visible: opacity > 0

                Behavior on opacity { NumberAnimation { duration: Theme.animFast } }

                PillButton {
                    iconName: "trash"
                    iconSize: 11
                    implicitWidth: 32
                    implicitHeight: 32
                    transparentIdle: true
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Remove playlist")
                    onClicked: root.askRemove(row.playlist.id, row.playlist.title)
                }
            }

            Icon {
                name: "chevronRight"
                size: 11
                color: Theme.textMuted
            }
        }
    }

    // An open saved playlist, with a back button
    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.spacing
        visible: YouTubeController.savedOpenId !== ""

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.spacing
            Layout.rightMargin: Theme.padding
            Layout.topMargin: Theme.spacing
            spacing: Theme.spacing

            PillButton {
                iconName: "back"
                iconSize: 12
                implicitWidth: 38
                implicitHeight: 34
                onClicked: YouTubeController.closeSavedPlaylist()
            }

            Label {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                text: YouTubeController.savedOpenTitle
                color: Theme.text
                font.pixelSize: Theme.fontSizeLarge
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            PillButton {
                iconName: "trash"
                iconSize: 11
                implicitWidth: 34
                implicitHeight: 34
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Remove playlist")
                onClicked: root.askRemove(YouTubeController.savedOpenId, YouTubeController.savedOpenTitle)
            }

            PillButton {
                filled: true
                iconName: "play"
                iconSize: 11
                text: qsTr("Play all")
                implicitHeight: 34
                onClicked: YouTubeController.playList(YouTubeController.savedOpenSongs, 0, YouTubeController.savedOpenTitle)
            }
        }

        ListView {
            bottomMargin: Util.barsInset
            populate: ListPopulate {}
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: YouTubeController.savedOpenSongs
            boundsBehavior: Flickable.StopAtBounds
            flickDeceleration: Theme.flickDeceleration
            maximumFlickVelocity: Theme.flickVelocity
            synchronousDrag: true
            ScrollBar.vertical: ScrollBar {}

            // A song here plays the playlist from that song.
            delegate: YtTrackRow {
                required property var modelData
                required property int index
                song: modelData
                listSongs: YouTubeController.savedOpenSongs
                listIndex: index
                listTitle: YouTubeController.savedOpenTitle
                x: 4
                width: ListView.view.width - 8
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.spacing
        visible: YouTubeController.savedOpenId === ""

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.padding
            Layout.rightMargin: Theme.padding
            Layout.topMargin: Theme.spacing
            spacing: Theme.spacing

            TextField {
                id: field
                Layout.fillWidth: true
                implicitHeight: 44
                leftPadding: 42
                rightPadding: 16
                placeholderText: qsTr("Paste a YouTube video or playlist link")
                placeholderTextColor: Theme.textMuted
                color: Theme.text
                font.pixelSize: Theme.fontSize
                selectByMouse: true
                enabled: !YouTubeController.addingLink
                onAccepted: save()

                function save() {
                    if (text.trim() === "")
                        return
                    YouTubeController.addLink(text)
                    text = ""
                }

                background: Rectangle {
                    radius: height / 2
                    color: field.activeFocus ? Theme.fillStrong : Theme.fill
                    border.width: field.activeFocus ? 1 : 0
                    border.color: Theme.accent

                    Behavior on color { ColorAnimation { duration: Theme.animFast } }
                }

                Icon {
                    id: linkIcon
                    anchors.left: parent.left
                    anchors.leftMargin: 16
                    anchors.verticalCenter: parent.verticalCenter
                    name: YouTubeController.addingLink ? "refresh" : "link"
                    size: 13
                    color: field.activeFocus ? Theme.accent : Theme.textMuted

                    RotationAnimation on rotation {
                        running: YouTubeController.addingLink
                        from: 0
                        to: 360
                        duration: 1100
                        loops: Animation.Infinite
                        onRunningChanged: if (!running) linkIcon.rotation = 0
                    }
                }
            }

            PillButton {
                text: qsTr("Save")
                implicitHeight: 44
                enabled: field.text.trim() !== "" && !YouTubeController.addingLink
                onClicked: field.save()
            }
        }

        ListView {
            id: list
            bottomMargin: Util.barsInset
            populate: ListPopulate {}
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: YouTubeController.savedSongs
            boundsBehavior: Flickable.StopAtBounds
            flickDeceleration: Theme.flickDeceleration
            maximumFlickVelocity: Theme.flickVelocity
            synchronousDrag: true
            ScrollBar.vertical: ScrollBar {}

            // Saved playlists first, then the saved songs' count and "Play all"
            header: Column {
                width: ListView.view.width
                bottomPadding: YouTubeController.savedSongs.length > 0 ? Theme.spacing : 0

                Repeater {
                    model: YouTubeController.savedPlaylists

                    delegate: SavedPlaylistRow {
                        required property var modelData
                        playlist: modelData
                        x: 4
                        width: parent.width - 8
                    }
                }

                RowLayout {
                    x: Theme.padding
                    width: parent.width - 2 * Theme.padding
                    visible: YouTubeController.savedSongs.length > 0

                    Label {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        text: YouTubeController.savedSongs.length === 1 ? qsTr("1 saved song")
                                                                       : qsTr("%1 saved songs").arg(YouTubeController.savedSongs.length)
                        color: Theme.textMuted
                        font.pixelSize: Theme.fontSizeSmall
                    }

                    PillButton {
                        filled: true
                        iconName: "play"
                        iconSize: 11
                        text: qsTr("Play all")
                        implicitHeight: 36
                        onClicked: YouTubeController.playList(YouTubeController.savedSongs, 0, qsTr("Saved"))
                    }
                }
            }

            // A song here plays the saved songs from that song.
            delegate: YtTrackRow {
                id: row
                required property var modelData
                required property int index
                song: modelData
                listSongs: YouTubeController.savedSongs
                listIndex: index
                listTitle: qsTr("Saved")
                showSave: false
                showRemove: true
                x: 4
                width: ListView.view.width - 8
                onRemoveRequested: YouTubeController.removeSaved(row.index)
            }

            YtStatus {
                anchors.centerIn: parent
                width: parent.width - 2 * Theme.padding
                emptyText: list.count === 0 && YouTubeController.savedPlaylists.length === 0
                           && !YouTubeController.addingLink
                           ? qsTr("Paste YouTube links above, or use the bookmark button on any song, to build your own library. No account needed.")
                           : ""
            }
        }
    }
}
