pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Home tab: Trending (India's trending songs), For you (YouTube Music's home
// shelves: playlists, albums, songs; a card opens its songs over the tabs,
// YtCollectionView) and Moods & genres. For you is shown first.
Item {
    id: root

    // The pointer is over (or dragging) a sideways shelf: a drawer holding this
    // view must not take the drag as a swipe to close.
    readonly property bool swipeBlocked: shelvesBusy > 0
    property int shelvesBusy: 0 // shelves hovered or moving
    property int section: 1 // 0 Trending, 1 For you, 2 Moods & genres
    // For you is scrolling, or scrolled away from its top (see PullToClose)
    readonly property bool pageBusy: section === 1 && (forYou.dragging || forYou.moving || !forYou.atYBeginning)

    Component.onCompleted: {
        if (YouTubeController.homeShelves.length === 0)
            YouTubeController.loadHome()
    }

    Row {
        id: sections
        x: Theme.padding
        spacing: Theme.spacing

        Repeater {
            model: [qsTr("Trending"), qsTr("For you"), qsTr("Moods & genres")]

            delegate: PillButton {
                required property string modelData
                required property int index
                text: modelData
                implicitHeight: 34
                active: root.section === index
                onClicked: root.section = index
            }
        }
    }

    // Trending and Moods load when first shown.
    Loader {
        anchors.fill: content
        active: root.section === 0 || item !== null
        visible: root.section === 0
        sourceComponent: YtTrendingView {}
    }

    Loader {
        anchors.fill: content
        active: root.section === 2 || item !== null
        visible: root.section === 2
        sourceComponent: YtMoodsView {}
    }

    Item {
        id: content
        anchors.top: sections.bottom
        anchors.topMargin: Theme.spacing
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        visible: root.section === 1

        Flickable {
            id: forYou
            bottomMargin: Util.barsInset
            anchors.fill: parent
            contentHeight: shelvesColumn.implicitHeight + Theme.padding
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            flickDeceleration: Theme.flickDeceleration
            maximumFlickVelocity: Theme.flickVelocity
            synchronousDrag: true
            ScrollBar.vertical: ScrollBar {}

            ColumnLayout {
                id: shelvesColumn
                width: parent.width
                spacing: Theme.spacing

                Repeater {
                    model: YouTubeController.homeShelves

                    delegate: YtShelf {
                        required property var modelData
                        Layout.fillWidth: true
                        title: modelData.title
                        items: modelData.items
                        songs: modelData.songs
                        onBusyChanged: root.shelvesBusy += busy ? 1 : -1
                        Component.onDestruction: if (busy) root.shelvesBusy -= 1
                    }
                }
            }
        }

        // Over the view, not inside the shelves' scroll area: with no shelves that
        // area is only a few pixels tall and would clip the message.
        YtStatus {
            anchors.centerIn: parent
            width: parent.width - 2 * Theme.padding
            loading: YouTubeController.homeLoading
            loadingText: qsTr("Loading YouTube Music…")
            errorText: YouTubeController.homeError
            emptyText: YouTubeController.homeShelves.length === 0 && !YouTubeController.homeLoading
                       && YouTubeController.homeError === "" ? qsTr("Nothing here right now.") : ""
            onRetry: YouTubeController.loadHome()
        }
    }
}
