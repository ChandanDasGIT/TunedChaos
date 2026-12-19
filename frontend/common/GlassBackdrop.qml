import QtQuick

// A bar's glass (Settings > Appearance > Glass), inside the bar's rounded shape.
// Put it first in the bar, so the bar's content draws over it. Nothing shows
// when off. It shows `behindRect` of `behind`, blurred, with `overRect` of
// `over` (an item in another layer, e.g. a popup; the same part by default) on top. A header gives
// `scrollArea` instead: it then shows the rows of the list shown there that
// have scrolled up past it.
ShaderEffect {
    id: glass

    property real radius: 0
    property real bottomRadius: radius
    property Item behind: null
    property Item over: null
    property rect behindRect
    property rect overRect: behindRect
    property color shadeColor: Theme.glassShade
    property real outlineAmount: SettingsController.glassOutline
    property Item scrollArea: null

    anchors.fill: parent
    visible: SettingsController.glassOn && shown !== null

    // What it shows, and which part
    readonly property Item shown: scrollArea ? (scroller ? scroller.contentItem : null) : behind
    readonly property rect shownRect: scrollArea && scroller
                                      ? Qt.rect(scroller.contentX - scrollerAt.x, scroller.contentY - scrollerAt.y, width, height)
                                      : behindRect

    // The list in scrollArea shown now (the largest visible vertical one), and where it is
    property Flickable scroller: null
    property point scrollerAt
    function findScroller() {
        let best = null
        let bestArea = 0
        const walk = (item) => {
            for (const child of item.children) {
                if (!child.visible || child.opacity < 0.5 || child === glass)
                    continue
                if (child instanceof Flickable) {
                    const vertical = child.flickableDirection !== Flickable.HorizontalFlick
                                     && !(child instanceof ListView && child.orientation === ListView.Horizontal)
                    if (vertical && child.width * child.height > bestArea) {
                        best = child
                        bestArea = child.width * child.height
                    }
                    continue
                }
                walk(child)
            }
        }
        walk(scrollArea)
        scroller = best
        if (best)
            scrollerAt = best.mapToItem(glass, 0, 0)
    }
    Timer {
        interval: 250
        repeat: true
        triggeredOnStart: true
        running: glass.scrollArea !== null && SettingsController.glassThroughBars && glass.parent && glass.parent.visible
        onTriggered: glass.findScroller()
        onRunningChanged: if (!running) glass.scroller = null
    }

    // (read by glass.frag)
    readonly property size itemSize: Qt.size(width, height)
    readonly property real pxPerUnit: Screen.devicePixelRatio
    readonly property real texPerUnit: pxPerUnit * picture.scale
    readonly property real refraction: SettingsController.glassRefraction
    readonly property real saturation: SettingsController.glassSaturation
    readonly property real outline: outlineAmount
    readonly property real blur: SettingsController.glassBlur
    readonly property real pad: 24
    readonly property color shade: shadeColor
    readonly property real haze: SettingsController.glassHaze
    readonly property color hazeColor: Theme.glassHaze
    readonly property real grain: SettingsController.glassGrain
    readonly property var source: picture
    readonly property var overSource: overPicture

    fragmentShader: "qrc:/qt/qml/TunedChaos/frontend/common/glass.frag.qsb"

    // What is behind, a little past each edge (at half size when it is blurred anyway)
    ShaderEffectSource {
        id: picture
        readonly property real scale: SettingsController.glassPictureScale
        visible: false
        sourceItem: glass.visible ? glass.shown : null
        sourceRect: Qt.rect(glass.shownRect.x - glass.pad, glass.shownRect.y - glass.pad,
                            glass.width + 2 * glass.pad, glass.height + 2 * glass.pad)
        textureSize: Qt.size(Math.max(1, Math.ceil(sourceRect.width * glass.pxPerUnit * scale)),
                             Math.max(1, Math.ceil(sourceRect.height * glass.pxPerUnit * scale)))
        mipmap: true
        live: true
        recursive: false
    }
    ShaderEffectSource {
        id: overPicture
        visible: false
        sourceItem: picture.sourceItem ? glass.over || nothing : null
        sourceRect: glass.over ? Qt.rect(glass.overRect.x - glass.pad, glass.overRect.y - glass.pad,
                                         picture.sourceRect.width, picture.sourceRect.height)
                               : Qt.rect(0, 0, 1, 1)
        textureSize: glass.over ? picture.textureSize : Qt.size(1, 1)
        mipmap: true
        live: true
        recursive: false
    }
    Item {
        id: nothing
        width: 1
        height: 1
    }
}
