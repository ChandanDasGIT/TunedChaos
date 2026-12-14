import QtQuick
import QtQuick.Controls

// A mood or genre in the Moods & genres grid: its name on a tile with
// YouTube's colour for it (a stripe on the left, a faint tint); opens its page.
Rectangle {
    id: tile

    required property var mood // { title, params, color }
    readonly property color accent: tile.mood.color.a > 0 ? tile.mood.color : Theme.accent

    height: 56
    radius: Theme.radius
    color: Qt.tint(Theme.fill, Qt.alpha(tile.accent, hover.hovered ? 0.22 : 0.12))
    border.width: 1
    border.color: Qt.alpha(tile.accent, hover.hovered ? 0.45 : 0.2)
    scale: tap.pressed ? 0.97 : 1
    clip: true

    Behavior on color { ColorAnimation { duration: Theme.animFast } }
    Behavior on border.color { ColorAnimation { duration: Theme.animFast } }
    Behavior on scale { NumberAnimation { duration: Theme.animFast; easing.type: Theme.easing } }

    HoverHandler {
        id: hover
        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        id: tap
        onTapped: YouTubeController.openCategory(tile.mood.params, tile.mood.title)
    }

    Rectangle {
        id: stripe
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: 8
        width: 4
        radius: 2
        color: tile.accent
    }

    Label {
        textFormat: Text.PlainText
        anchors.left: stripe.right
        anchors.leftMargin: 12
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        text: tile.mood.title
        color: Theme.text
        font.pixelSize: Theme.fontSize
        font.weight: Font.DemiBold
        elide: Text.ElideRight
    }
}
