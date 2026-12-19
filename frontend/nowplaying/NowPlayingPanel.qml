import QtQuick
import QtQuick.Controls

// Now-playing panel: album art, track info and playback controls. Track
// details (and Quit, with background playing) sit at the top right; the way to
// the other panels is the navigation bar at the bottom of the window.
Rectangle {
    id: root

    // Settings' cover size: 0 = the square (60%) .. 1 = edge to edge (100%).
    readonly property real coverSpread: (SettingsController.coverSize - 60) / 40
    // How far this panel sits from the window's edges (0: stay inside the panel).
    property real edgeTop: 0
    property real edgeSide: 0
    // A panel lies over this one. Scrolling lists there don't fully take a click, so
    // TapHandlers here would still fire: the ones that can be hit turn off. (Not
    // `enabled` on this whole panel: its controls would dim as the panel slides.)
    property bool covered: false

    // Lyrics replace the cover and title; the seek bar and controls stay.
    property bool lyricsOpen: false
    // 0 = cover .. 1 = lyrics. The cover flies into the lyrics' mini cover
    // while the titles fade out and the lyrics rise in; closing runs it backwards.
    property real lyricsProgress: lyricsOpen ? 1 : 0
    readonly property real titlesOpacity: 1 - Math.min(1, lyricsProgress * 2)

    Behavior on lyricsProgress { NumberAnimation { duration: 460; easing.type: Easing.InOutCubic } }

    signal detailsRequested()
    signal equalizerRequested()
    signal quitRequested()

    color: "transparent" // the window's cover-tinted gradient shows through

    Row {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: Theme.spacing
        spacing: 6
        z: 1 // over a cover reaching the edges

        // With background playing, closing the window doesn't quit: this does.
        PillButton {
            visible: SettingsController.backgroundPlayback
            iconName: "power"
            iconSize: 14
            implicitWidth: 40
            implicitHeight: 40
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Quit (Ctrl+Q)")
            onClicked: root.quitRequested()
        }
    }

    // Everything below the top button bar.
    Item {
        id: area
        anchors.fill: parent
        // Room for the power button when it shows; otherwise the cover gets it.
        anchors.topMargin: SettingsController.backgroundPlayback ? 56 : Theme.padding
        anchors.bottomMargin: 4 + Util.barsInset
    }

    Column {
        id: content

        // Height of everything except the cover, so the cover takes what is left.
        readonly property real otherHeight: spacer.height + titleLabel.height + subtitleLabel.height
                                            + seekBar.height + controls.height + 5 * spacing

        anchors.centerIn: area
        width: Math.min(area.width - 4 * Theme.padding, 520)
        spacing: Theme.spacing // tight: the cover gets the height

        // Square, shrinks to leave room for the controls.
        AlbumArt {
            id: art

            // Where it flies to: the lyrics' mini cover, in this column's coordinates.
            readonly property point target: {
                root.lyricsProgress // re-evaluated on every animation step
                return lyrics.coverSlot.mapToItem(content, 0, 0)
            }

            anchors.horizontalCenter: parent.horizontalCenter
            readonly property real room: area.height - content.otherHeight // above the title
            readonly property real squareSide: Math.max(80, Math.min(parent.width, room))

            width: squareSide + (parent.width - squareSide) * root.coverSpread
            height: squareSide + Math.max(0, room - squareSide) * root.coverSpread
            spread: root.coverSpread
            bleedTop: root.coverSpread * (area.y + root.edgeTop)
            bleedSide: root.coverSpread * ((root.width - width) / 2 + root.edgeSide)
            path: PlayerController.source
            thumbnail: PlaylistController.currentThumbnail
            playing: PlayerController.playing || root.lyricsOpen // full size while it flies
            // (stays "visible": the column must keep its place, or the controls jump)
            opacity: 1 - lyrics.phase(0.85, 1) // the mini cover takes over at the end
            transform: [
                Scale {
                    xScale: 1 + (lyrics.coverSlot.width / art.width - 1) * root.lyricsProgress
                    yScale: xScale
                },
                Translate {
                    x: (art.target.x - art.x) * root.lyricsProgress
                    y: (art.target.y - art.y) * root.lyricsProgress
                }
            ]
        }

        Item { id: spacer; width: 1; height: 2 }

        FadeLabel {
            id: titleLabel
            width: parent.width
            opacity: root.titlesOpacity
            text: PlaylistController.currentTitle !== "" ? PlaylistController.currentTitle
                : PlayerController.hasTrack ? PlayerController.title : qsTr("Nothing playing")
            color: Theme.text
            font.pixelSize: Theme.fontSizeTitle
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
        }

        FadeLabel {
            id: subtitleLabel
            width: parent.width
            opacity: root.titlesOpacity
            text: PlayerController.errorString !== "" ? PlayerController.errorString
                : PlaylistController.currentTitle !== "" ? PlaylistController.currentSubtitle
                : PlayerController.hasTrack ? "" : qsTr("Drop a folder to start")
            color: PlayerController.errorString !== "" ? Theme.error : Theme.textMuted
            font.pixelSize: Theme.fontSize
            horizontalAlignment: Text.AlignHCenter
        }

        SeekBar {
            id: seekBar
            width: parent.width
            covered: root.covered
            onDetailsRequested: root.detailsRequested()
        }

        // The controls, kept close together: buttons and toggles, volume, visualizer
        Column {
            id: controls
            width: parent.width
            spacing: 4

            TransportControls {
                id: transport
                anchors.horizontalCenter: parent.horizontalCenter
                lyricsOpen: root.lyricsOpen
                onLyricsToggled: root.lyricsOpen = !root.lyricsOpen
            }

            VolumeSlider {
                id: volume
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.min(parent.width, 290)
                onEqualizerRequested: root.equalizerRequested()
            }

            Visualizer {
                id: visualizer
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.min(parent.width, 260)
            }
        }
    }

    // Fills the space of the cover and title, above the seek bar.
    LyricsView {
        id: lyrics
        x: area.x + (area.width - width) / 2
        y: area.y
        width: Math.min(area.width - 2 * Theme.padding, 640)
        height: Math.max(0, content.y + seekBar.y - Theme.padding - y)
        progress: root.lyricsProgress
        covered: root.covered
        visible: progress > 0
        onCloseRequested: root.lyricsOpen = false
    }
}
