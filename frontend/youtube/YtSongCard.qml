import QtQuick
import QtQuick.Controls

// A song on a shelf: tap to play it (with its Mix if autoplay is on); hold
// and drag it onto the Queue or the player.
Item {
    id: card

    required property var modelData
    readonly property bool isCurrent: PlayerController.source === "ytmusic:" + card.modelData.videoId

    width: 140
    height: 196
    scale: cardHover.hovered ? 1.03 : 1

    Behavior on scale { NumberAnimation { duration: Theme.anim; easing.type: Theme.easing } }

    HoverHandler {
        id: cardHover
        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        onTapped: if (tapCount === 1) {
            if (card.isCurrent)
                PlayerController.togglePlayPause()
            else
                YouTubeController.play(card.modelData)
        }
    }

    DragSource {
        payload: function() {
            return { items: [card.modelData], title: card.modelData.title || "",
                     subtitle: card.modelData.artists || "", cover: card.modelData.thumbnail || "" }
        }
    }

    YtThumbnail {
        id: art
        width: 140
        height: 140
        source: card.modelData.thumbnail || ""
        hue: (card.modelData.title || "").length % 10 / 10

        // "Now playing" overlay
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: "#99000000"
            opacity: card.isCurrent ? 1 : 0
            visible: opacity > 0

            Behavior on opacity { NumberAnimation { duration: Theme.anim } }

            PlayingBars {
                anchors.centerIn: parent
                playing: card.isCurrent && PlayerController.playing
            }
        }
    }

    Label {
        textFormat: Text.PlainText
        anchors.top: art.bottom
        anchors.topMargin: 6
        width: parent.width
        text: card.modelData.title || ""
        color: card.isCurrent ? Theme.accent : Theme.text
        font.pixelSize: Theme.fontSize
        font.weight: Font.DemiBold
        elide: Text.ElideRight
    }

    Label {
        textFormat: Text.PlainText
        anchors.top: art.bottom
        anchors.topMargin: 24
        width: parent.width
        text: card.modelData.artists || ""
        color: Theme.textMuted
        font.pixelSize: Theme.fontSizeSmall
        elide: Text.ElideRight
        maximumLineCount: 2
        wrapMode: Text.WordWrap
    }
}
