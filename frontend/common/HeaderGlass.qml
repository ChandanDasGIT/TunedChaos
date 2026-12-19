import QtQuick

// A panel header's glass: the rows of the list below that have scrolled up past
// the header show through it, blurred.
GlassBackdrop {
    radius: Theme.radiusCard - 1
    bottomRadius: 0
    outlineAmount: 0
    shadeColor: "transparent"
}
