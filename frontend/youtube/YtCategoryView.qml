pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// An opened mood / genre (from Moods & genres), over the tabs, with a back
// button: its songs, playlists and albums as shelves.
ColumnLayout {
    id: root

    readonly property bool swipeBlocked: shelvesBusy > 0
    // The page is scrolling, or scrolled away from its top (see PullToClose)
    readonly property bool pageBusy: page.dragging || page.moving || !page.atYBeginning
    property int shelvesBusy: 0

    spacing: Theme.spacing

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
            onClicked: YouTubeController.closeCategory()
        }

        Label {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            text: YouTubeController.categoryTitle
            color: Theme.text
            font.pixelSize: Theme.fontSizeLarge
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }
    }

    Item {
        Layout.fillWidth: true
        Layout.fillHeight: true

        Flickable {
            id: page
            bottomMargin: Util.barsInset
            anchors.fill: parent
            contentHeight: shelves.implicitHeight + Theme.padding
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            flickDeceleration: Theme.flickDeceleration
            maximumFlickVelocity: Theme.flickVelocity
            synchronousDrag: true
            ScrollBar.vertical: ScrollBar {}

            ColumnLayout {
                id: shelves
                width: parent.width
                spacing: Theme.spacing

                Repeater {
                    model: YouTubeController.categoryShelves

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

        YtStatus {
            anchors.centerIn: parent
            width: parent.width - 2 * Theme.padding
            loading: YouTubeController.categoryLoading
            loadingText: qsTr("Loading…")
            errorText: YouTubeController.categoryError
            onRetry: YouTubeController.closeCategory()
        }
    }
}
