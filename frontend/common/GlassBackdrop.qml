import QtQuick

// A panel's glass (Settings > Appearance > Glass): what lies behind the panel,
// blurred, under a light glaze, inside the panel's rounded shape. Put it first
// in the panel, so the panel's content draws over it. Nothing shows when off.
ShaderEffect {
    id: glass

    property real radius: 0

    anchors.fill: parent
    visible: SettingsController.glassBackdrop && Util.glassBackdrop !== null

    // (read by glass.frag)
    readonly property size itemSize: Qt.size(width, height)
    readonly property real pxPerUnit: Screen.devicePixelRatio
    readonly property size windowPx: Window.window ? Qt.size(Window.window.width * pxPerUnit,
                                                             Window.window.height * pxPerUnit)
                                                   : Qt.size(1, 1)
    readonly property real flipY: GraphicsInfo.api === GraphicsInfo.OpenGL ? 1 : 0
    readonly property real refraction: SettingsController.glassRefraction
    readonly property real rim: SettingsController.glassRim
    readonly property color shade: Theme.glassShade
    readonly property var backdrop: Util.glassBackdrop

    fragmentShader: "qrc:/qt/qml/TunedChaos/frontend/common/glass.frag.qsb"
}
