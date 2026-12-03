pragma ComponentBehavior: Bound
import QtQuick
import "."

Item {
    id: art
    width: 220
    height: 200

    property bool facingRight: true
    property real eyeOpen: 1
    property real blink: 0
    property real pupilX: 0
    property real pupilY: 0
    property real headTilt: 0
    property real headDrop: 0
    property real earLift: 0.2
    property real earTwitch: 0
    property real mouthOpen: 0
    property real brow: 0
    property real happy: 0
    property real sit: 0
    property real sleep: 0
    property real loco: 0
    property real walkPhase: 0
    property real hop: 0
    property real stretch: 0
    property real squash: 0
    property real dangle: 0
    property real dragLean: 0
    property real bodyLean: 0
    property real scratch: 0
    property real grass: 0
    property bool tongue: false
    property string charm: "observe"

    property real breathPhase

    readonly property real unit: 4
    readonly property real breath: Math.sin(breathPhase * Math.PI * 2)
    readonly property real legSwing: Math.sin(walkPhase * Math.PI * 2) * (7 + 8 * loco) * Math.min(1, loco)
    readonly property real walkBob: loco > 0.01 ? Math.abs(Math.sin(walkPhase * Math.PI * 2)) * (1.6 + 1.8 * loco) : 0
    readonly property real localPupilX: facingRight ? pupilX : -pupilX
    readonly property real localPupilY: pupilY
    readonly property color charmColor: charm === "suggest" ? Theme.wheat
                                            : charm === "approve" ? Theme.pasture
                                            : charm === "automate" ? Theme.brass
                                            : Theme.slate

    // Pixel layers, built once at load. Each run is a horizontal strip of one
    // colour on the low-resolution sprite grid (grid cell = `unit` pixels).
    property var woolRuns: []
    property var faceRuns: []
    property var capRuns: []
    property var collarRuns: []
    property var bellRuns: []
    property var earRuns: []
    property var eyeRuns: []
    property var legRuns: []
    property var mouthRuns: []

    Component.onCompleted: buildSheep()

    // ------------------------------------------------------------------
    // Tiny pixel-grid rasteriser. The whole character is authored as
    // overlapping rounded lobes / discs on an integer grid, then flattened
    // to colour runs so it renders as crisp stepped pixel clusters.
    // ------------------------------------------------------------------

    function newGrid(w, h) {
        var d = []
        for (var i = 0; i < w * h; i++) {
            d.push("")
        }
        return { w: w, h: h, d: d }
    }

    function px(g, x, y, c) {
        if (x < 0 || y < 0 || x >= g.w || y >= g.h) {
            return
        }
        g.d[y * g.w + x] = c
    }

    function gp(g, x, y) {
        if (x < 0 || y < 0 || x >= g.w || y >= g.h) {
            return ""
        }
        return g.d[y * g.w + x]
    }

    function disc(g, cx, cy, r, c) {
        var rr = r * r
        for (var y = Math.floor(cy - r); y <= Math.ceil(cy + r); y++) {
            for (var x = Math.floor(cx - r); x <= Math.ceil(cx + r); x++) {
                var dx = x - cx
                var dy = y - cy
                if (dx * dx + dy * dy <= rr) {
                    px(g, x, y, c)
                }
            }
        }
    }

    function lobe(g, cx, cy, rx, ry, base, light, dark) {
        for (var y = Math.floor(cy - ry); y <= Math.ceil(cy + ry); y++) {
            for (var x = Math.floor(cx - rx); x <= Math.ceil(cx + rx); x++) {
                var nx = (x - cx) / rx
                var ny = (y - cy) / ry
                if (nx * nx + ny * ny <= 1) {
                    var c = base
                    if (ny < -0.3 && nx < 0.4) {
                        c = light
                    } else if (ny > 0.55) {
                        c = dark
                    }
                    px(g, x, y, c)
                }
            }
        }
    }

    function outlineGrid(g, color) {
        var res = newGrid(g.w, g.h)
        for (var y = 0; y < g.h; y++) {
            for (var x = 0; x < g.w; x++) {
                var c = gp(g, x, y)
                if (c !== "") {
                    px(res, x, y, c)
                } else if (gp(g, x - 1, y) !== "" || gp(g, x + 1, y) !== ""
                           || gp(g, x, y - 1) !== "" || gp(g, x, y + 1) !== "") {
                    px(res, x, y, color)
                }
            }
        }
        return res
    }

    function toRuns(g, ox, oy) {
        var runs = []
        for (var y = 0; y < g.h; y++) {
            var x = 0
            while (x < g.w) {
                var c = g.d[y * g.w + x]
                if (c === "") {
                    x++
                    continue
                }
                var w = 1
                while (x + w < g.w && g.d[y * g.w + x + w] === c) {
                    w++
                }
                runs.push({ x: x + ox, y: y + oy, w: w, h: 1, c: c })
                x += w
            }
        }
        return runs
    }

    function fromRows(rows, map) {
        var h = rows.length
        var w = rows[0].length
        var g = newGrid(w, h)
        for (var y = 0; y < h; y++) {
            for (var x = 0; x < w; x++) {
                var ch = rows[y].charAt(x)
                if (map[ch] !== undefined) {
                    px(g, x, y, map[ch])
                }
            }
        }
        return g
    }

    function buildSheep() {
        var OUT = Theme.sheepOutline.toString()
        var W_MAIN = Theme.woolMain.toString()
        var W_LIGHT = Theme.woolLight.toString()
        var W_SEC = Theme.woolSecond.toString()
        var W_PEACH = Theme.woolPeach.toString()
        var W_CREASE = Theme.woolCrease.toString()
        var F_MAIN = Theme.faceMain.toString()
        var F_SHADOW = Theme.faceShadow.toString()
        var F_OUT = Theme.faceOutline.toString()
        var C_MAIN = Theme.collarMain.toString()
        var C_SHADOW = Theme.collarShadow.toString()
        var C_HI = Theme.collarHighlight.toString()
        var G_MAIN = Theme.bellMain.toString()
        var G_HI = Theme.bellHighlight.toString()
        var G_SHADOW = Theme.bellShadow.toString()
        var G_OUT = Theme.bellOutline.toString()
        var M_MAIN = Theme.smileMain.toString()
        var M_DARK = Theme.smileDark.toString()

        // ---- wool: a large, uneven cloud built from overlapping lobes ----
        var wool = newGrid(55, 50)
        var lobes = [
            [21, 33, 11, 6], [33, 33, 10, 6], [27, 34, 12, 5],
            [12, 28, 9, 9], [9, 22, 8, 9], [14, 21, 8, 8],
            [42, 28, 9, 9], [45, 22, 8, 9], [40, 21, 8, 8],
            [20, 17, 10, 8], [34, 17, 10, 8],
            [16, 12, 9, 7], [38, 12, 9, 7], [27, 13, 12, 8],
            [6, 24, 4, 5], [49, 24, 4, 5],
            [17, 7, 6, 4], [37, 7, 6, 4], [27, 8, 7, 4]
        ]
        for (var i = 0; i < lobes.length; i++) {
            var L = lobes[i]
            var base = (i % 2 === 0) ? W_MAIN : W_SEC
            lobe(wool, L[0], L[1], L[2], L[3], base, W_LIGHT, W_PEACH)
        }
        for (var tx = 0; tx < 55; tx++) {
            for (var ty = 0; ty < 50; ty++) {
                if (gp(wool, tx, ty) !== "") {
                    px(wool, tx, ty, W_LIGHT)
                    break
                }
            }
            for (var by = 49; by >= 0; by--) {
                if (gp(wool, tx, by) !== "") {
                    px(wool, tx, by, W_CREASE)
                    break
                }
            }
        }
        art.woolRuns = toRuns(outlineGrid(wool, OUT), 0, 0)

        // ---- face: broad plum oval with a small red smile ----
        var face = newGrid(55, 50)
        lobe(face, 27, 19, 17, 8, F_MAIN, F_MAIN, F_SHADOW)
        lobe(face, 27, 22, 16, 6, F_MAIN, F_MAIN, F_SHADOW)
        px(face, 23, 24, M_MAIN)
        px(face, 31, 24, M_MAIN)
        px(face, 24, 25, M_MAIN)
        px(face, 25, 25, M_MAIN)
        px(face, 29, 25, M_MAIN)
        px(face, 30, 25, M_MAIN)
        px(face, 26, 26, M_DARK)
        px(face, 27, 26, M_DARK)
        px(face, 28, 26, M_DARK)
        art.faceRuns = toRuns(outlineGrid(face, F_OUT), -10, -10)

        // ---- front wool clusters that overlap the face edges ----
        var cap = newGrid(55, 50)
        var caps = [[27, 11, 13, 4], [20, 12, 7, 4], [34, 12, 7, 4]]
        for (var j = 0; j < caps.length; j++) {
            var C = caps[j]
            lobe(cap, C[0], C[1], C[2], C[3], (j % 2 === 0) ? W_MAIN : W_SEC, W_LIGHT, W_PEACH)
        }
        art.capRuns = toRuns(outlineGrid(cap, W_CREASE), -10, -10)

        // ---- collar: red band wrapping the lower contour of the face ----
        var collar = newGrid(55, 50)
        for (var a = 38; a <= 142; a += 2) {
            var rad = a * Math.PI / 180
            disc(collar, 27 + 15 * Math.cos(rad), 20 + 9.5 * Math.sin(rad), 2, C_MAIN)
        }
        for (var cy2 = 0; cy2 < 50; cy2++) {
            for (var cx2 = 0; cx2 < 55; cx2++) {
                if (gp(collar, cx2, cy2) === C_MAIN && gp(collar, cx2, cy2 - 1) === "") {
                    px(collar, cx2, cy2, C_HI)
                }
            }
        }
        art.collarRuns = toRuns(outlineGrid(collar, C_SHADOW), -10, -10)

        // ---- golden bell ----
        var bellRows = [
            "....O....",
            "...OGO...",
            "...OGO...",
            "..OGGGO..",
            "..OGHGO..",
            ".OGGHGGO.",
            ".OGGGGGO.",
            "OGGGGGGGO",
            "OGGGGGGGO",
            ".OOOOOOO."
        ]
        var bell = fromRows(bellRows, { "O": G_OUT, "G": G_MAIN, "H": G_HI })
        for (var byy = 0; byy < bell.h; byy++) {
            for (var bxx = 0; bxx < bell.w; bxx++) {
                if (gp(bell, bxx, byy) === G_MAIN && bxx >= 6) {
                    px(bell, bxx, byy, G_SHADOW)
                }
            }
        }
        art.bellRuns = toRuns(bell, 0, 0)

        // ---- ears: short, rounded, floppy plum lobes ----
        var earRows = [
            "..OOOO..",
            ".OFFFFO.",
            "OFFFFFFO",
            ".OFFFFO.",
            "..OOOO.."
        ]
        art.earRuns = toRuns(fromRows(earRows, { "O": F_OUT, "F": F_MAIN }), 0, 0)

        // ---- eyes: small, solid, vertically-elongated ovals ----
        var eyeRows = ["OO", "OO", "OO"]
        art.eyeRuns = toRuns(fromRows(eyeRows, { "O": F_OUT }), 0, 0)

        // ---- legs: four short dark-plum stumps ----
        var legRows = [
            "..O..",
            ".OFO.",
            ".OFO.",
            ".OFO.",
            ".OFO.",
            ".OFO.",
            ".OFO.",
            ".OFO.",
            ".OFO.",
            ".OOO."
        ]
        art.legRuns = toRuns(fromRows(legRows, { "O": F_OUT, "F": F_MAIN }), 0, 0)

        // ---- open-mouth overlay (used only while eating / yawning) ----
        var mouth = newGrid(7, 5)
        disc(mouth, 3, 2, 2.2, F_OUT)
        art.mouthRuns = toRuns(mouth, 0, 0)
    }

    NumberAnimation on breathPhase {
        from: 0
        to: 1
        duration: art.sleep > 0.5 ? 3300 : 2600
        loops: Animation.Infinite
        easing.type: Easing.InOutSine
    }

    Component {
        id: pixelRun

        Rectangle {
            required property var modelData

            x: modelData.x * art.unit
            y: modelData.y * art.unit
            width: modelData.w * art.unit
            height: modelData.h * art.unit
            color: modelData.c
            antialiasing: false
        }
    }

    Rectangle {
        id: contactShadow
        x: 48
        y: 180
        width: 124
        height: 12
        radius: 6
        color: Theme.shadow
        opacity: 0.9 - art.hop * 0.4
        scale: 1 - art.hop * 0.16
        transformOrigin: Item.Center
        z: 0
    }

    // Facing left is a left-right mirror only. (`scale: -1` would flip both
    // axes, which is a half turn: the sheep upside down.)
    Item {
        id: flip
        anchors.fill: parent
        transform: Scale {
            origin.x: flip.width / 2
            origin.y: flip.height / 2
            xScale: art.facingRight ? 1 : -1
            yScale: 1
        }
        z: 1

        Item {
            id: legA
            x: 54
            y: 144
            width: 20
            height: 40
            z: 1
            rotation: art.legSwing * 0.8 + art.sit * 40 + art.sleep * 45 + art.dangle * 8 + art.scratch * 30
            transformOrigin: Item.Top

            Repeater {
                model: art.legRuns
                delegate: pixelRun
            }
        }

        Item {
            id: legB
            x: 82
            y: 145
            width: 20
            height: 40
            z: 1
            rotation: -art.legSwing * 0.8 + art.sit * 40 + art.sleep * 45 - art.dangle * 8
            transformOrigin: Item.Top

            Repeater {
                model: art.legRuns
                delegate: pixelRun
            }
        }

        Item {
            id: legC
            x: 114
            y: 144
            width: 20
            height: 40
            z: 1
            rotation: -art.legSwing * 0.8 + art.sleep * 30 + art.dangle * 10
            transformOrigin: Item.Top

            Repeater {
                model: art.legRuns
                delegate: pixelRun
            }
        }

        Item {
            id: legD
            x: 142
            y: 145
            width: 20
            height: 40
            z: 1
            rotation: art.legSwing * 0.8 + art.sleep * 30 - art.dangle * 10
            transformOrigin: Item.Top

            Repeater {
                model: art.legRuns
                delegate: pixelRun
            }
        }

        Item {
            id: bodyGroup
            x: 0
            y: -art.hop * 14 + art.sleep * 11 + art.sit * 4 + art.walkBob
            width: 220
            height: 200
            z: 2
            rotation: art.bodyLean + art.dragLean - art.sit * 5 + art.sleep * 2 - art.scratch * 2
            transformOrigin: Item.Bottom
            transform: Scale {
                origin.x: 110
                origin.y: 200
                xScale: 1 - art.breath * 0.006 + art.squash * 0.06 - art.stretch * 0.015 - art.hop * 0.01
                yScale: 1 + art.breath * 0.012 * (1 - art.sleep * 0.55) - art.squash * 0.07 + art.stretch * 0.03 + art.hop * 0.02
            }

            Item {
                id: woolSprite

                Repeater {
                    model: art.woolRuns
                    delegate: pixelRun
                }
            }

            Item {
                id: headGroup
                x: 40
                y: 40
                width: 140
                height: 84
                z: 2
                rotation: art.headTilt + art.sleep * 6 - art.sit * 2 + art.localPupilX * 0.9
                transformOrigin: Item.Bottom

                Item {
                    id: earL
                    x: -24
                    y: 30
                    width: 32
                    height: 20
                    transformOrigin: Item.Right
                    rotation: art.earLift * 26 - art.sleep * 16 + art.earTwitch

                    Repeater {
                        model: art.earRuns
                        delegate: pixelRun
                    }
                }

                Item {
                    id: earR
                    x: 128
                    y: 30
                    width: 32
                    height: 20
                    transformOrigin: Item.Left
                    rotation: -art.earLift * 26 + art.sleep * 16 - art.earTwitch

                    Repeater {
                        model: art.earRuns
                        delegate: pixelRun
                    }
                }

                Item {
                    id: faceSprite

                    Repeater {
                        model: art.faceRuns
                        delegate: pixelRun
                    }
                }

                Item {
                    id: capSprite

                    Repeater {
                        model: art.capRuns
                        delegate: pixelRun
                    }
                }

                Item {
                    id: eyeL
                    x: 40 + art.localPupilX * 1.6
                    y: 30 + art.localPupilY * 1.2
                    width: 8
                    height: 12
                    visible: art.happy < 0.45 && art.sleep < 0.55 && art.eyeOpen > 0.04
                    transform: Scale {
                        origin.x: 4
                        origin.y: 6
                        yScale: Math.max(0.08, art.eyeOpen * (1 - art.blink * 0.9))
                    }

                    Repeater {
                        model: art.eyeRuns
                        delegate: pixelRun
                    }
                }

                Item {
                    id: eyeR
                    x: 88 + art.localPupilX * 1.6
                    y: 30 + art.localPupilY * 1.2
                    width: 8
                    height: 12
                    visible: art.happy < 0.45 && art.sleep < 0.55 && art.eyeOpen > 0.04
                    transform: Scale {
                        origin.x: 4
                        origin.y: 6
                        yScale: Math.max(0.08, art.eyeOpen * (1 - art.blink * 0.9))
                    }

                    Repeater {
                        model: art.eyeRuns
                        delegate: pixelRun
                    }
                }

                Rectangle {
                    x: 38
                    y: 34
                    width: 12
                    height: 3
                    radius: 1.5
                    color: Theme.faceOutline
                    rotation: art.sleep > 0.55 ? 0 : -9
                    visible: art.happy > 0.45 || art.sleep > 0.55
                }

                Rectangle {
                    x: 86
                    y: 34
                    width: 12
                    height: 3
                    radius: 1.5
                    color: Theme.faceOutline
                    rotation: art.sleep > 0.55 ? 0 : 9
                    visible: art.happy > 0.45 || art.sleep > 0.55
                }

                Item {
                    id: mouthSprite
                    x: 54
                    y: 54
                    width: 28
                    height: 20
                    visible: art.mouthOpen > 0.12
                    opacity: Math.min(1, art.mouthOpen * 2)

                    Repeater {
                        model: art.mouthRuns
                        delegate: pixelRun
                    }
                }

                Item {
                    id: collarSprite

                    Repeater {
                        model: art.collarRuns
                        delegate: pixelRun
                    }
                }

                Item {
                    id: bellSprite
                    x: 50
                    y: 68
                    width: 36
                    height: 40

                    Repeater {
                        model: art.bellRuns
                        delegate: pixelRun
                    }

                    Rectangle {
                        x: 12
                        y: 28
                        width: 12
                        height: 12
                        radius: 6
                        color: Theme.bellOutline
                    }

                    Rectangle {
                        x: 14
                        y: 30
                        width: 8
                        height: 8
                        radius: 4
                        color: art.charmColor
                    }
                }
            }
        }

        Item {
            id: grassTuft
            x: 150
            y: 150
            width: 46
            height: 42
            z: 5
            opacity: art.grass
            visible: art.grass > 0.01

            Repeater {
                model: 5

                Rectangle {
                    required property int index

                    x: index * 7
                    y: 12 + (index % 3) * 2
                    width: 3
                    height: 24 + (index % 2) * 7
                    radius: 1.5
                    color: index % 2 ? Theme.pasture : Theme.pastureDeep
                    rotation: -18 + index * 9
                    transformOrigin: Item.Bottom
                }
            }
        }
    }

    Text {
        id: z1
        x: art.facingRight ? 168 : 34
        y: 62
        text: "z"
        font.family: Theme.fontCharacter
        font.pixelSize: 15
        color: Theme.ink
        opacity: 0
        visible: art.sleep > 0.6
        z: 6

        NumberAnimation on y {
            from: 64
            to: 30
            duration: 3000
            loops: Animation.Infinite
            easing.type: Easing.OutCubic
            running: z1.visible
        }

        SequentialAnimation on opacity {
            loops: Animation.Infinite
            running: z1.visible
            NumberAnimation { from: 0; to: 0.72; duration: 520; easing.type: Easing.OutQuad }
            PauseAnimation { duration: 420 }
            NumberAnimation { from: 0.72; to: 0; duration: 1460; easing.type: Easing.InQuad }
            PauseAnimation { duration: 600 }
        }
    }

    Text {
        id: z2
        x: art.facingRight ? 182 : 20
        y: 50
        text: "z"
        font.family: Theme.fontCharacter
        font.pixelSize: 11
        color: Theme.ink
        opacity: 0
        visible: art.sleep > 0.6
        z: 6

        NumberAnimation on y {
            from: 52
            to: 24
            duration: 3400
            loops: Animation.Infinite
            easing.type: Easing.OutCubic
            running: z2.visible
        }

        SequentialAnimation on opacity {
            loops: Animation.Infinite
            running: z2.visible
            PauseAnimation { duration: 700 }
            NumberAnimation { from: 0; to: 0.55; duration: 520 }
            PauseAnimation { duration: 560 }
            NumberAnimation { from: 0.55; to: 0; duration: 1500 }
            PauseAnimation { duration: 600 }
        }
    }
}
