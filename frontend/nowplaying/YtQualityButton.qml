import QtQuick
import QtQuick.Controls

// Beside the quality chip while a YouTube song plays: its audio quality
// (Settings > YouTube's setting); a YouTube song playing switches at once.
ControlButton {
    id: root

    property bool covered: false // a panel lies over this (see NowPlayingPanel)

    iconName: "sliders"
    iconSize: 11
    implicitWidth: Theme.touchOnly ? 30 : 22
    opacity: PlayerController.youtube && PlayerController.qualityText !== "" ? 1 : 0
    visible: opacity > 0
    enabled: !covered
    ToolTip.visible: hovered
    ToolTip.text: qsTr("YouTube audio quality")
    onClicked: menu.popup(root, 0, root.height)

    ThemedMenu {
        id: menu
        objectName: "ytQualityMenu"

        Instantiator {
            model: SettingsController.ytQualities

            delegate: Action {
                required property var modelData

                text: modelData.name
                icon.name: SettingsController.ytQuality === modelData.id ? "check" : ""
                onTriggered: SettingsController.ytQuality = modelData.id
            }

            onObjectAdded: (index, object) => menu.insertAction(index, object)
            onObjectRemoved: (index, object) => menu.removeAction(object)
        }
    }
}
