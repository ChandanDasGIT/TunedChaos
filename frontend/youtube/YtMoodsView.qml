pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls

// Moods & genres: YouTube Music's moods and genres as equal tiles in an even
// grid (as many columns as fit, filling the width); one opens its page
// (YtCategoryView) over the tabs.
Item {
    id: root

    readonly property real gap: Theme.spacing
    readonly property real minTileWidth: 160
    readonly property real gridWidth: width - 2 * Theme.padding
    readonly property int columns: Math.max(2, Math.floor((gridWidth + gap) / (minTileWidth + gap)))
    readonly property real tileWidth: (gridWidth - (columns - 1) * gap) / columns

    Component.onCompleted: {
        if (YouTubeController.moodGroups.length === 0)
            YouTubeController.loadMoods()
    }

    Flickable {
        bottomMargin: Util.barsInset
        anchors.fill: parent
        contentHeight: groups.implicitHeight + Theme.padding
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        flickDeceleration: Theme.flickDeceleration
        maximumFlickVelocity: Theme.flickVelocity
        synchronousDrag: true
        ScrollBar.vertical: ScrollBar {}

        Column {
            id: groups
            x: Theme.padding
            width: root.gridWidth
            spacing: Theme.padding

            Repeater {
                model: YouTubeController.moodGroups

                delegate: Column {
                    id: group
                    required property var modelData
                    width: root.gridWidth
                    spacing: Theme.spacing

                    Label {
                        textFormat: Text.PlainText
                        topPadding: Theme.spacing
                        text: group.modelData.title
                        color: Theme.text
                        font.pixelSize: Theme.fontSizeLarge
                        font.weight: Font.DemiBold
                    }

                    Grid {
                        columns: root.columns
                        spacing: root.gap

                        Repeater {
                            model: group.modelData.moods

                            delegate: YtMoodTile {
                                required property var modelData
                                mood: modelData
                                width: root.tileWidth
                            }
                        }
                    }
                }
            }
        }
    }

    YtStatus {
        anchors.centerIn: parent
        width: parent.width - 2 * Theme.padding
        loading: YouTubeController.moodsLoading
        loadingText: qsTr("Loading moods & genres…")
        errorText: YouTubeController.moodsError
        emptyText: YouTubeController.moodGroups.length === 0 && !YouTubeController.moodsLoading
                   && YouTubeController.moodsError === "" ? qsTr("Nothing here right now.") : ""
        onRetry: YouTubeController.loadMoods()
    }
}
