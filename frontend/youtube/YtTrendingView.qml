pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Trending: India's trending songs (a song plays the list from there).
Item {
    id: root

    Component.onCompleted: {
        if (YouTubeController.trendingSongs.length === 0)
            YouTubeController.loadTrending()
    }

    ListView {
        id: list
        bottomMargin: Util.barsInset
        anchors.fill: parent
        clip: true
        model: YouTubeController.trendingSongs
        boundsBehavior: Flickable.StopAtBounds
        flickDeceleration: Theme.flickDeceleration
        maximumFlickVelocity: Theme.flickVelocity
        synchronousDrag: true
        ScrollBar.vertical: ScrollBar {}

        header: RowLayout {
            x: Theme.padding
            width: ListView.view.width - 2 * Theme.padding
            height: 52
            spacing: Theme.spacing

            Label {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                text: YouTubeController.trendingTitle
                color: Theme.text
                font.pixelSize: Theme.fontSizeLarge
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
        }

        // A song here plays the trending list from that song.
        delegate: YtTrackRow {
            required property var modelData
            required property int index
            song: modelData
            listSongs: YouTubeController.trendingSongs
            listIndex: index
            listTitle: YouTubeController.trendingTitle
            x: 4
            width: ListView.view.width - 8
        }
    }

    YtStatus {
        anchors.centerIn: parent
        width: parent.width - 2 * Theme.padding
        loading: YouTubeController.trendingLoading
        loadingText: qsTr("Loading what's trending…")
        errorText: YouTubeController.trendingError
        emptyText: YouTubeController.trendingSongs.length === 0 && !YouTubeController.trendingLoading
                   && YouTubeController.trendingError === "" ? qsTr("Nothing trending here right now.") : ""
        onRetry: YouTubeController.loadTrending()
    }
}
