pragma Singleton
import QtQuick

QtObject {
    readonly property color fleece: "#F7F1E3"
    readonly property color fleeceShade: "#E6DAC4"
    readonly property color paper: "#FBF7EE"
    readonly property color paperEdge: "#E2D5BE"
    readonly property color ink: "#2E2A26"
    readonly property color inkSoft: "#5B544C"
    readonly property color pasture: "#6FAE5E"
    readonly property color pastureDeep: "#4E8742"
    readonly property color wheat: "#EFC94C"
    readonly property color wheatDeep: "#C9A22F"
    readonly property color rose: "#D87A6A"
    readonly property color roseDeep: "#B45C4E"
    readonly property color slate: "#8FB3C7"
    readonly property color slateDeep: "#62879C"
    readonly property color brass: "#C7953D"
    readonly property color leather: "#6A4A33"
    readonly property color night: "#3A4256"
    readonly property color shadow: "#2E2E2A26"

    readonly property real outline: 2.2
    readonly property real hairline: 1.4
    readonly property real radiusBubble: 14
    readonly property real radiusPanel: 20

    // Pixel sheep character palette (chunky pixel-art redesign)
    readonly property color woolMain: "#FDE7D5"
    readonly property color woolLight: "#FFF0E4"
    readonly property color woolSecond: "#F7DCCD"
    readonly property color woolPeach: "#EFC4B2"
    readonly property color woolCrease: "#DFAE9F"
    readonly property color sheepOutline: "#2E211C"

    readonly property color faceMain: "#614958"
    readonly property color faceShadow: "#4B3748"
    readonly property color faceOutline: "#100D12"

    readonly property color collarMain: "#F04430"
    readonly property color collarShadow: "#B83226"
    readonly property color collarHighlight: "#FF6443"

    readonly property color bellMain: "#F8BF2C"
    readonly property color bellHighlight: "#FFE17A"
    readonly property color bellMid: "#E9A91A"
    readonly property color bellShadow: "#B97812"
    readonly property color bellOutline: "#342018"

    readonly property color smileMain: "#E94432"
    readonly property color smileDark: "#B93229"

    readonly property string fontCharacter: "Pixelify Sans"
    readonly property string fontBody: "Nunito"

    // Type scale
    readonly property int displaySize: 20
    readonly property int bodySize: 15
    readonly property int smallSize: 12

    // Spacing scale
    readonly property int space1: 4
    readonly property int space2: 8
    readonly property int space3: 12
    readonly property int space4: 16
    readonly property int space6: 24
    readonly property int space8: 32

    readonly property int durationQuick: 150
    readonly property int durationBase: 240
    readonly property int durationSlow: 420
    readonly property int durationBreath: 2600
}
