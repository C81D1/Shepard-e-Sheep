pragma ComponentBehavior: Bound
import QtQuick
import "."

Item {
    id: root
    width: 220
    height: 200

    property bool facingRight: true
    property bool allowIdle: true
    property bool paused: false
    property bool cursorNear: false
    property string charm: "observe"
    property string baseState: "idle"
    property string actionName: ""
    property bool isTransient: false
    property bool dragging: false
    property var pendingAnim: null

    property bool isSleeping: state === "sleeping"
    property bool isWorking: state === "working"
    property bool isMoving: state === "walking" || state === "running"
    property bool isDancing: state === "dancing"

    // Dancing. The style comes from the music (see Sheep.qml); beats arrive
    // as calls to danceBeat().
    property string danceStyle: "bounce"
    property real beatMs: 500
    property real danceStrength: 0.6
    property int danceSide: 1
    property int danceCount: 0
    property int fakeBeats: 0

    signal didChangeState(string name)
    signal petRequested()

    state: "idle"

    QtObject {
        id: pose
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
        property real lookDir: 1
    }

    SheepArt {
        id: art
        anchors.fill: parent
        facingRight: root.facingRight
        eyeOpen: pose.eyeOpen
        blink: pose.blink
        pupilX: pose.pupilX
        pupilY: pose.pupilY
        headTilt: pose.headTilt
        headDrop: pose.headDrop
        earLift: pose.earLift
        earTwitch: pose.earTwitch
        mouthOpen: pose.mouthOpen
        brow: pose.brow
        happy: pose.happy
        sit: pose.sit
        sleep: pose.sleep
        loco: pose.loco
        walkPhase: pose.walkPhase
        hop: pose.hop
        stretch: pose.stretch
        squash: pose.squash
        dangle: pose.dangle
        dragLean: pose.dragLean
        bodyLean: pose.bodyLean
        scratch: pose.scratch
        grass: pose.grass
        tongue: pose.tongue
        charm: root.charm
    }

    states: [
        State {
            name: "idle"
            PropertyChanges {
                target: pose
                eyeOpen: 1
                headTilt: 0
                headDrop: 0
                earLift: 0.2
                mouthOpen: 0
                brow: 0
                happy: 0
                sit: 0
                sleep: 0
                loco: 0
                bodyLean: 0
                grass: 0
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "dancing"
            PropertyChanges {
                target: pose
                eyeOpen: 1
                headTilt: 0
                headDrop: 0
                earLift: 0.35
                mouthOpen: 0
                brow: 0
                happy: 0
                sit: 0
                sleep: 0
                loco: 0
                bodyLean: 0
                grass: 0
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },        State {
            name: "walking"
            PropertyChanges {
                target: pose
                eyeOpen: 1
                headTilt: 0
                headDrop: 0
                earLift: 0.35
                mouthOpen: 0
                brow: 0
                happy: 0
                sit: 0
                sleep: 0
                loco: 1
                bodyLean: 1
                grass: 0
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "running"
            PropertyChanges {
                target: pose
                eyeOpen: 1.05
                headTilt: 1
                headDrop: 0
                earLift: -0.12
                mouthOpen: 0
                brow: 0.04
                happy: 0
                sit: 0
                sleep: 0
                loco: 2
                bodyLean: 5
                grass: 0
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "sleeping"
            PropertyChanges {
                target: pose
                eyeOpen: 0
                headTilt: 7
                headDrop: 10
                earLift: -0.5
                mouthOpen: 0
                brow: 0
                happy: 0
                sit: 0.3
                sleep: 1
                loco: 0
                bodyLean: 0
                grass: 0
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "sitting"
            PropertyChanges {
                target: pose
                eyeOpen: 0.75
                headTilt: 0
                headDrop: -3
                earLift: 0.1
                mouthOpen: 0
                brow: 0
                happy: 0
                sit: 1
                sleep: 0
                loco: 0
                bodyLean: 0
                grass: 0
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "eating"
            PropertyChanges {
                target: pose
                eyeOpen: 0.7
                headTilt: 20
                headDrop: 24
                earLift: 0.5
                mouthOpen: 0.1
                brow: 0
                happy: 0
                sit: 0
                sleep: 0
                loco: 0
                bodyLean: 1
                grass: 1
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "working"
            PropertyChanges {
                target: pose
                eyeOpen: 0.85
                headTilt: -3
                headDrop: 2
                earLift: 0.5
                mouthOpen: 0
                brow: 0.08
                happy: 0
                sit: 0
                sleep: 0
                loco: 0
                bodyLean: 1
                grass: 0
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "looking"
            PropertyChanges {
                target: pose
                eyeOpen: 1
                headTilt: 0
                headDrop: 0
                earLift: 0.55
                mouthOpen: 0
                brow: 0
                happy: 0.06
                sit: 0
                sleep: 0
                loco: 0
                bodyLean: 0
                grass: 0
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "yawning"
            PropertyChanges {
                target: pose
                eyeOpen: 0.15
                headTilt: -8
                headDrop: -2
                earLift: 0.8
                mouthOpen: 1
                brow: -0.2
                happy: 0.15
                sit: 0
                sleep: 0.16
                loco: 0
                bodyLean: -1
                grass: 0
                dangle: 0
                stretch: 0.7
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "sniffing"
            PropertyChanges {
                target: pose
                eyeOpen: 0.9
                headTilt: 10
                headDrop: 9
                earLift: 0.9
                mouthOpen: 0
                brow: 0
                happy: 0
                sit: 0.15
                sleep: 0
                loco: 0
                bodyLean: 2
                grass: 0
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "scratching"
            PropertyChanges {
                target: pose
                eyeOpen: 0.9
                headTilt: -8
                headDrop: -2
                earLift: 0.35
                mouthOpen: 0
                brow: 0.15
                happy: 0
                sit: 0.2
                sleep: 0
                loco: 0
                bodyLean: -3
                grass: 0
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 1
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "celebrating"
            PropertyChanges {
                target: pose
                eyeOpen: 0.25
                headTilt: -6
                headDrop: -1
                earLift: 1
                mouthOpen: 0.4
                brow: 0
                happy: 1
                sit: 0
                sleep: 0
                loco: 0
                bodyLean: -1
                grass: 0
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "confused"
            PropertyChanges {
                target: pose
                eyeOpen: 1
                headTilt: 17
                headDrop: 0
                earLift: 0.15
                mouthOpen: 0
                brow: 0.8
                happy: 0
                sit: 0
                sleep: 0
                loco: 0
                bodyLean: -1
                grass: 0
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "alert"
            PropertyChanges {
                target: pose
                eyeOpen: 1.35
                headTilt: -5
                headDrop: -3
                earLift: 1
                mouthOpen: 0.25
                brow: 0.25
                happy: 0
                sit: 0
                sleep: 0
                loco: 0
                bodyLean: -5
                grass: 0
                dangle: 0
                stretch: 0.3
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "petting"
            PropertyChanges {
                target: pose
                eyeOpen: 0.3
                headTilt: 4
                headDrop: -1
                earLift: 1
                mouthOpen: 0.2
                brow: 0
                happy: 1
                sit: 0
                sleep: 0
                loco: 0
                bodyLean: 0
                grass: 0
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "dragging"
            PropertyChanges {
                target: pose
                eyeOpen: 1.2
                headTilt: 0
                headDrop: 0
                earLift: -0.05
                mouthOpen: 0.15
                brow: 0
                happy: 0
                sit: 0
                sleep: 0
                loco: 0
                bodyLean: 0
                grass: 0
                dangle: 1
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "waking"
            PropertyChanges {
                target: pose
                eyeOpen: 1.25
                headTilt: -5
                headDrop: -3
                earLift: 1
                mouthOpen: 0.15
                brow: 0
                happy: 0
                sit: 0
                sleep: 0
                loco: 0
                bodyLean: -2
                grass: 0
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: false
            }
        },
        State {
            name: "mischief"
            PropertyChanges {
                target: pose
                eyeOpen: 0.95
                headTilt: -11
                headDrop: 0
                earLift: 0.95
                mouthOpen: 0.4
                brow: 0
                happy: 0.75
                sit: 0
                sleep: 0
                loco: 0
                bodyLean: -1
                grass: 0
                dangle: 0
                stretch: 0
                squash: 0
                scratch: 0
                hop: 0
                dragLean: 0
                pupilX: 0
                pupilY: 0
                tongue: true
            }
        }
    ]

    transitions: Transition {
        NumberAnimation {
            target: pose
            properties: "eyeOpen,headTilt,headDrop,earLift,mouthOpen,brow,happy,sit,sleep,loco,bodyLean,grass,dangle,stretch,squash,scratch,hop,dragLean,pupilX,pupilY"
            duration: 240
            easing.type: Easing.InOutQuad
        }
    }

    NumberAnimation {
        target: pose
        property: "walkPhase"
        from: 0
        to: 1
        duration: pose.loco > 1.5 ? 360 : 620
        loops: Animation.Infinite
        running: pose.loco > 0.05
        easing.type: Easing.Linear
    }

    SequentialAnimation {
        id: blinkAnim

        NumberAnimation {
            target: pose
            property: "blink"
            from: 0
            to: 1
            duration: 55
            easing.type: Easing.InQuad
        }

        NumberAnimation {
            target: pose
            property: "blink"
            from: 1
            to: 0
            duration: 75
            easing.type: Easing.OutQuad
        }
    }

    SequentialAnimation {
        id: earTwitchAnim

        NumberAnimation {
            target: pose
            property: "earTwitch"
            from: 0
            to: 5
            duration: 90
            easing.type: Easing.OutQuad
        }

        NumberAnimation {
            target: pose
            property: "earTwitch"
            from: 5
            to: 0
            duration: 160
            easing.type: Easing.InOutQuad
        }
    }

    SequentialAnimation {
        id: chewAnim
        loops: Animation.Infinite
        running: root.state === "eating" && !root.isTransient

        NumberAnimation {
            target: pose
            property: "mouthOpen"
            from: 0.08
            to: 0.72
            duration: 170
            easing.type: Easing.InOutQuad
        }

        NumberAnimation {
            target: pose
            property: "mouthOpen"
            from: 0.72
            to: 0.08
            duration: 190
            easing.type: Easing.InOutQuad
        }

        PauseAnimation { duration: 220 }
    }

    SequentialAnimation {
        id: lookAnim
        onFinished: root.finishTransient()

        ParallelAnimation {
            NumberAnimation {
                target: pose
                property: "headTilt"
                to: pose.lookDir * 11
                duration: 420
                easing.type: Easing.OutCubic
            }

            NumberAnimation {
                target: pose
                property: "pupilX"
                to: pose.lookDir * 2.6
                duration: 320
                easing.type: Easing.OutCubic
            }

            NumberAnimation {
                target: pose
                property: "pupilY"
                to: -0.6
                duration: 320
                easing.type: Easing.OutCubic
            }

            NumberAnimation {
                target: pose
                property: "earLift"
                to: 0.8
                duration: 300
                easing.type: Easing.OutQuad
            }
        }

        PauseAnimation { duration: 900 }
    }

    SequentialAnimation {
        id: sniffAnim
        onFinished: root.finishTransient()

        NumberAnimation {
            target: pose
            property: "headDrop"
            to: 13
            duration: 340
            easing.type: Easing.InOutQuad
        }

        NumberAnimation {
            target: pose
            property: "headDrop"
            to: 8
            duration: 280
            easing.type: Easing.InOutQuad
        }

        NumberAnimation {
            target: pose
            property: "headDrop"
            to: 13
            duration: 300
            easing.type: Easing.InOutQuad
        }

        NumberAnimation {
            target: pose
            property: "headDrop"
            to: 9
            duration: 280
            easing.type: Easing.InOutQuad
        }

        PauseAnimation { duration: 220 }
    }

    SequentialAnimation {
        id: scratchAnim
        loops: 3
        onFinished: root.finishTransient()

        NumberAnimation {
            target: pose
            property: "scratch"
            from: 0
            to: 1
            duration: 120
            easing.type: Easing.OutQuad
        }

        NumberAnimation {
            target: pose
            property: "scratch"
            from: 1
            to: 0
            duration: 160
            easing.type: Easing.InQuad
        }
    }

    SequentialAnimation {
        id: celebrateAnim
        onFinished: root.finishTransient()

        ParallelAnimation {
            NumberAnimation {
                target: pose
                property: "hop"
                to: 1
                duration: 170
                easing.type: Easing.OutQuad
            }

            NumberAnimation {
                target: pose
                property: "stretch"
                to: 0.8
                duration: 170
                easing.type: Easing.OutQuad
            }
        }

        ParallelAnimation {
            NumberAnimation {
                target: pose
                property: "hop"
                to: 0
                duration: 220
                easing.type: Easing.OutBounce
            }

            NumberAnimation {
                target: pose
                property: "stretch"
                to: 0
                duration: 220
                easing.type: Easing.OutQuad
            }
        }

        PauseAnimation { duration: 70 }

        NumberAnimation {
            target: pose
            property: "hop"
            to: 0.7
            duration: 160
            easing.type: Easing.OutQuad
        }

        NumberAnimation {
            target: pose
            property: "hop"
            to: 0
            duration: 220
            easing.type: Easing.OutBounce
        }

        PauseAnimation { duration: 260 }
    }

    // ---- dancing -------------------------------------------------------
    // One short animation per beat. Each is shorter than a beat, so the sheep
    // settles before the next one and never stacks moves up.

    // A relaxed hop with the body leaning to alternate sides.
    SequentialAnimation {
        id: bounceAnim

        ParallelAnimation {
            NumberAnimation { target: pose; property: "hop"; to: 0.35 + root.danceStrength * 0.45; duration: root.beatMs * 0.2; easing.type: Easing.OutQuad }
            NumberAnimation { target: pose; property: "bodyLean"; to: 3.5 * root.danceSide; duration: root.beatMs * 0.2; easing.type: Easing.OutQuad }
            NumberAnimation { target: pose; property: "happy"; to: 1; duration: 120 }
            NumberAnimation { target: pose; property: "earLift"; to: 0.7; duration: root.beatMs * 0.2 }
        }
        ParallelAnimation {
            NumberAnimation { target: pose; property: "hop"; to: 0; duration: root.beatMs * 0.3; easing.type: Easing.OutBounce }
            NumberAnimation { target: pose; property: "squash"; to: 0.5; duration: root.beatMs * 0.12 }
            NumberAnimation { target: pose; property: "earLift"; to: 0.1; duration: root.beatMs * 0.3 }
        }
        NumberAnimation { target: pose; property: "squash"; to: 0; duration: root.beatMs * 0.2 }
    }

    // Nod hard on the beat with the ears flying.
    SequentialAnimation {
        id: headbangAnim

        ParallelAnimation {
            NumberAnimation { target: pose; property: "headTilt"; to: 11 + root.danceStrength * 12; duration: root.beatMs * 0.16; easing.type: Easing.OutQuad }
            NumberAnimation { target: pose; property: "hop"; to: 0.2 + root.danceStrength * 0.25; duration: root.beatMs * 0.16; easing.type: Easing.OutQuad }
            NumberAnimation { target: pose; property: "bodyLean"; to: 3 * root.danceSide; duration: root.beatMs * 0.16 }
            NumberAnimation { target: pose; property: "earLift"; to: -0.55; duration: root.beatMs * 0.16 }
            NumberAnimation { target: pose; property: "happy"; to: 1; duration: 90 }
        }
        ParallelAnimation {
            NumberAnimation { target: pose; property: "headTilt"; to: -5; duration: root.beatMs * 0.4; easing.type: Easing.OutCubic }
            NumberAnimation { target: pose; property: "hop"; to: 0; duration: root.beatMs * 0.3; easing.type: Easing.OutBounce }
            NumberAnimation { target: pose; property: "bodyLean"; to: 0; duration: root.beatMs * 0.4 }
            NumberAnimation { target: pose; property: "earLift"; to: 0.6; duration: root.beatMs * 0.4; easing.type: Easing.OutBack }
        }
        NumberAnimation { target: pose; property: "headTilt"; to: 0; duration: root.beatMs * 0.2 }
    }

    // Slow lean from side to side with the head swinging the other way.
    SequentialAnimation {
        id: swayAnim

        ParallelAnimation {
            NumberAnimation { target: pose; property: "bodyLean"; to: 6 * root.danceSide; duration: root.beatMs * 0.9; easing.type: Easing.InOutSine }
            NumberAnimation { target: pose; property: "headTilt"; to: -5 * root.danceSide; duration: root.beatMs * 0.9; easing.type: Easing.InOutSine }
            NumberAnimation { target: pose; property: "hop"; to: 0.12; duration: root.beatMs * 0.45; easing.type: Easing.InOutSine }
            NumberAnimation { target: pose; property: "happy"; to: 1; duration: 300 }
            NumberAnimation { target: pose; property: "earLift"; to: 0.5 + 0.15 * root.danceSide; duration: root.beatMs * 0.9 }
        }
        NumberAnimation { target: pose; property: "hop"; to: 0; duration: root.beatMs * 0.1 }
    }

    // Quick little steps: a big hop and a small one, leaning opposite ways.
    SequentialAnimation {
        id: footworkAnim

        ParallelAnimation {
            NumberAnimation { target: pose; property: "hop"; to: 0.5; duration: root.beatMs * 0.14; easing.type: Easing.OutQuad }
            NumberAnimation { target: pose; property: "bodyLean"; to: 7 * root.danceSide; duration: root.beatMs * 0.14 }
            NumberAnimation { target: pose; property: "headTilt"; to: -6 * root.danceSide; duration: root.beatMs * 0.14 }
            NumberAnimation { target: pose; property: "mouthOpen"; to: 0.5; duration: root.beatMs * 0.14 }
        }
        NumberAnimation { target: pose; property: "hop"; to: 0; duration: root.beatMs * 0.18; easing.type: Easing.OutBounce }
        ParallelAnimation {
            NumberAnimation { target: pose; property: "hop"; to: 0.28; duration: root.beatMs * 0.12; easing.type: Easing.OutQuad }
            NumberAnimation { target: pose; property: "bodyLean"; to: -5 * root.danceSide; duration: root.beatMs * 0.12 }
            NumberAnimation { target: pose; property: "headTilt"; to: 5 * root.danceSide; duration: root.beatMs * 0.12 }
        }
        ParallelAnimation {
            NumberAnimation { target: pose; property: "hop"; to: 0; duration: root.beatMs * 0.18; easing.type: Easing.OutBounce }
            NumberAnimation { target: pose; property: "mouthOpen"; to: 0; duration: root.beatMs * 0.18 }
        }
    }

    // Keeps the rhythm going if the detector misses a beat. Real beats
    // restart it, so it never fights the music.
    Timer {
        id: danceMetronome
        repeat: true
        running: root.isDancing && !root.paused
        interval: root.beatMs * 1.7

        onTriggered: {
            if (root.fakeBeats >= 8) {
                stop()
                return
            }
            interval = root.beatMs
            root.danceBeat(0.35, true)
        }
    }
    SequentialAnimation {
        id: petAnim
        onFinished: root.finishTransient()

        ParallelAnimation {
            NumberAnimation {
                target: pose
                property: "hop"
                to: 0.55
                duration: 150
                easing.type: Easing.OutQuad
            }

            NumberAnimation {
                target: pose
                property: "stretch"
                to: 0.4
                duration: 150
                easing.type: Easing.OutQuad
            }
        }

        NumberAnimation {
            target: pose
            property: "hop"
            to: 0
            duration: 220
            easing.type: Easing.OutBounce
        }

        PauseAnimation { duration: 140 }
    }

    SequentialAnimation {
        id: mischiefAnim
        onFinished: root.finishTransient()

        ParallelAnimation {
            NumberAnimation {
                target: pose
                property: "hop"
                to: 0.45
                duration: 140
                easing.type: Easing.OutQuad
            }

            NumberAnimation {
                target: pose
                property: "stretch"
                to: 0.3
                duration: 140
                easing.type: Easing.OutQuad
            }
        }

        NumberAnimation {
            target: pose
            property: "hop"
            to: 0
            duration: 200
            easing.type: Easing.OutBounce
        }

        PauseAnimation { duration: 620 }
    }

    NumberAnimation {
        id: landAnim
        target: pose
        property: "squash"
        from: 0.85
        to: 0
        duration: 320
        easing.type: Easing.OutBack
    }

    ParallelAnimation {
        id: relaxLookAnim

        NumberAnimation {
            target: pose
            property: "pupilX"
            to: 0
            duration: 300
            easing.type: Easing.OutCubic
        }

        NumberAnimation {
            target: pose
            property: "pupilY"
            to: 0
            duration: 300
            easing.type: Easing.OutCubic
        }

        NumberAnimation {
            target: pose
            property: "headTilt"
            to: 0
            duration: 380
            easing.type: Easing.OutCubic
        }

        NumberAnimation {
            target: pose
            property: "earLift"
            to: root.baseEarLift()
            duration: 380
            easing.type: Easing.OutCubic
        }
    }

    Timer {
        id: actionDelay
        repeat: false

        onTriggered: {
            if (root.pendingAnim) {
                let next = root.pendingAnim
                root.pendingAnim = null
                next.start()
            }
        }
    }

    Timer {
        id: holdTimer
        repeat: false

        onTriggered: root.finishTransient()
    }

    Timer {
        id: restTimer
        repeat: false

        onTriggered: {
            if (!root.paused && root.baseState === "sitting") {
                root.setBaseState("idle")
            }
        }
    }

    Timer {
        id: eatTimer
        repeat: false

        onTriggered: {
            if (root.baseState === "eating") {
                root.setBaseState("idle")
            }
        }
    }

    Timer {
        id: blinkTimer
        interval: 4200
        repeat: true
        running: !root.isSleeping

        onTriggered: {
            interval = 2800 + Math.random() * 4200
            if (!root.isTransient && pose.eyeOpen > 0.5 && pose.happy < 0.5) {
                blinkAnim.restart()
            }
        }
    }

    Timer {
        id: earTimer
        interval: 8000
        repeat: true
        running: root.state === "idle" && !root.isTransient && !root.dragging

        onTriggered: {
            interval = 6500 + Math.random() * 6500
            if (!root.isTransient && !root.cursorNear) {
                earTwitchAnim.restart()
            }
        }
    }

    Timer {
        id: idleTimer
        interval: 7000
        repeat: true
        running: root.allowIdle && !root.paused && !root.dragging && !root.isTransient
                 && !root.cursorNear && (root.state === "idle" || root.state === "sitting")

        onTriggered: {
            interval = 6000 + Math.random() * 8000
            if (!running) {
                return
            }
            root.maybeDoSomething()
        }
    }

    Item {
        id: workingCharm
        x: root.facingRight ? 154 : 34
        y: 18
        width: 34
        height: 18
        z: 9
        visible: root.state === "working"
        opacity: visible ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 160 } }

        Rectangle {
            anchors.fill: parent
            radius: 9
            color: Theme.paper
            border.color: Theme.ink
            border.width: 1.5
            rotation: -2
        }

        Row {
            anchors.centerIn: parent
            spacing: 3

            Repeater {
                model: 3

                Rectangle {
                    id: workingDot
                    required property int index

                    width: 4
                    height: 4
                    radius: 2
                    color: Theme.inkSoft
                    opacity: 0.45

                    SequentialAnimation on opacity {
                        loops: Animation.Infinite
                        running: workingCharm.visible
                        PauseAnimation { duration: workingDot.index * 160 }
                        NumberAnimation { from: 0.35; to: 1; duration: 300 }
                        NumberAnimation { from: 1; to: 0.35; duration: 500 }
                        PauseAnimation { duration: 340 }
                    }
                }
            }
        }
    }

    Item {
        id: cue
        x: root.facingRight ? 166 : 26
        y: 12
        width: 30
        height: 30
        z: 9
        visible: root.state === "confused" || root.state === "alert"
        opacity: visible ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 160 } }

        Rectangle {
            anchors.fill: parent
            radius: 15
            color: Theme.paper
            border.color: root.state === "alert" ? Theme.roseDeep : Theme.ink
            border.width: 1.8
            rotation: -4
        }

        Text {
            anchors.centerIn: parent
            text: root.state === "alert" ? "!" : "?"
            color: root.state === "alert" ? Theme.roseDeep : Theme.ink
            font.family: Theme.fontCharacter
            font.pixelSize: 17
            rotation: 4
        }
    }

    Item {
        id: sparkles
        anchors.fill: parent
        z: 8
        visible: root.state === "celebrating"

        Repeater {
            model: 6

            Item {
                id: sparkle
                required property int index

                x: 32 + (sparkle.index % 3) * 64 + (sparkle.index > 2 ? 18 : 0)
                y: 34 + Math.floor(sparkle.index / 3) * 34 + (sparkle.index % 2) * 10
                width: 12
                height: 12
                rotation: sparkle.index * 23
                opacity: 0

                Rectangle {
                    anchors.centerIn: parent
                    width: 10
                    height: 2
                    radius: 1
                    color: Theme.wheat
                }

                Rectangle {
                    anchors.centerIn: parent
                    width: 2
                    height: 10
                    radius: 1
                    color: Theme.wheat
                }

                SequentialAnimation on opacity {
                    loops: Animation.Infinite
                    running: sparkles.visible
                    PauseAnimation { duration: sparkle.index * 70 }
                    NumberAnimation { from: 0; to: 0.9; duration: 220; easing.type: Easing.OutQuad }
                    NumberAnimation { from: 0.9; to: 0; duration: 520; easing.type: Easing.InQuad }
                    PauseAnimation { duration: 260 }
                }
            }
        }
    }

    function clamp(value, minimum, maximum) {
        return Math.max(minimum, Math.min(maximum, value))
    }

    function baseEarLift() {
        if (state === "walking") {
            return 0.35
        }
        if (state === "running") {
            return -0.12
        }
        if (state === "sitting") {
            return 0.1
        }
        return 0.2
    }

    function stopActions() {
        actionDelay.stop()
        pendingAnim = null
        lookAnim.stop()
        sniffAnim.stop()
        scratchAnim.stop()
        celebrateAnim.stop()
        petAnim.stop()
        mischiefAnim.stop()
        bounceAnim.stop()
        headbangAnim.stop()
        swayAnim.stop()
        footworkAnim.stop()
        holdTimer.stop()
    }

    function resumeBaseTimers() {
        restTimer.stop()
        eatTimer.stop()
        if (paused) {
            return
        }
        if (baseState === "sitting") {
            restTimer.interval = 9000 + Math.random() * 7000
            restTimer.restart()
        } else if (baseState === "eating") {
            eatTimer.interval = 6000 + Math.random() * 5000
            eatTimer.restart()
        }
    }

    function setBaseState(next) {
        if (!next) {
            next = "idle"
        }
        if (next === baseState && state === next && !isTransient) {
            return
        }
        stopActions()
        isTransient = false
        actionName = ""
        baseState = next
        state = next
        resumeBaseTimers()
        didChangeState(next)
    }

    function enterTransient(name) {
        if (dragging) {
            return false
        }
        stopActions()
        restTimer.stop()
        eatTimer.stop()
        isTransient = true
        actionName = name
        state = name
        didChangeState(name)
        return true
    }

    function finishTransient() {
        if (!isTransient) {
            return
        }
        stopActions()
        isTransient = false
        actionName = ""
        state = baseState
        resumeBaseTimers()
        didChangeState(state)
    }

    function playAnimationLater(animation, delay) {
        pendingAnim = animation
        actionDelay.interval = delay
        actionDelay.restart()
    }

    function canIdleAction() {
        return allowIdle && !paused && !dragging && !isTransient
                && (state === "idle" || state === "sitting")
    }

    function maybeDoSomething() {
        if (!canIdleAction() || cursorNear) {
            return
        }
        var roll = Math.random()
        if (state === "sitting") {
            if (roll < 0.3) {
                setBaseState("idle")
            } else if (roll < 0.48) {
                yawn()
            } else if (roll < 0.62) {
                lookAround()
            }
            return
        }
        if (roll < 0.16) {
            lookAround()
        } else if (roll < 0.27) {
            yawn()
        } else if (roll < 0.38) {
            sniff()
        } else if (roll < 0.47) {
            scratch()
        } else if (roll < 0.6) {
            setBaseState("sitting")
        } else if (roll < 0.72) {
            setBaseState("eating")
        } else if (roll < 0.8) {
            mischief()
        } else if (roll < 0.88) {
            lookAround()
        }
    }

    function lookAround() {
        if (!canIdleAction()) {
            return
        }
        if (!enterTransient("looking")) {
            return
        }
        pose.lookDir = Math.random() < 0.5 ? -1 : 1
        playAnimationLater(lookAnim, 220)
    }

    function yawn() {
        if (!canIdleAction()) {
            return
        }
        if (!enterTransient("yawning")) {
            return
        }
        holdTimer.interval = 1250
        holdTimer.restart()
    }

    function sniff() {
        if (!canIdleAction()) {
            return
        }
        if (!enterTransient("sniffing")) {
            return
        }
        playAnimationLater(sniffAnim, 220)
    }

    function scratch() {
        if (!canIdleAction()) {
            return
        }
        if (!enterTransient("scratching")) {
            return
        }
        playAnimationLater(scratchAnim, 220)
    }

    function mischief() {
        if (!canIdleAction()) {
            return
        }
        if (!enterTransient("mischief")) {
            return
        }
        playAnimationLater(mischiefAnim, 220)
    }

    function celebrate() {
        if (dragging) {
            return
        }
        if (state === "sleeping") {
            baseState = "idle"
        }
        if (!enterTransient("celebrating")) {
            return
        }
        playAnimationLater(celebrateAnim, 220)
    }

    function confused() {
        if (dragging) {
            return
        }
        if (state === "sleeping") {
            baseState = "idle"
        }
        if (!enterTransient("confused")) {
            return
        }
        holdTimer.interval = 1800
        holdTimer.restart()
    }

    function alert() {
        if (dragging) {
            return
        }
        if (state === "sleeping") {
            baseState = "idle"
        }
        if (!enterTransient("alert")) {
            return
        }
        holdTimer.interval = 2400
        holdTimer.restart()
    }

    function pet() {
        if (dragging) {
            return
        }
        if (state === "sleeping") {
            wake()
            return
        }
        if (!enterTransient("petting")) {
            return
        }
        petRequested()
        playAnimationLater(petAnim, 180)
    }

    function wake() {
        if (state !== "sleeping") {
            return
        }
        baseState = "idle"
        if (!enterTransient("waking")) {
            return
        }
        holdTimer.interval = 450
        holdTimer.restart()
    }

    function sleep() {
        setBaseState("sleeping")
    }

    function sit() {
        setBaseState("sitting")
    }

    function graze() {
        setBaseState("eating")
    }

    function walk() {
        setBaseState("walking")
    }

    function run() {
        setBaseState("running")
    }

    // ---- dancing API ----------------------------------------------------
    function setBeatPeriod(bpm) {
        // One animation per detected beat, never longer than a comfortable
        // step. Unknown tempo falls back to a middling pace.
        if (bpm > 40) {
            beatMs = clamp(60000 / bpm, 280, 800)
        } else {
            beatMs = 560
        }
    }

    function startDancing(style, bpm) {
        if (dragging || paused) {
            return
        }
        danceStyle = style
        setBeatPeriod(bpm)
        fakeBeats = 0
        danceCount = 0
        if (state === "sleeping") {
            baseState = "idle"
        }
        setBaseState("dancing")
        danceMetronome.interval = beatMs * 1.7
        danceMetronome.restart()
    }

    function setDanceStyle(style, bpm) {
        if (style !== danceStyle) {
            stopActions()
            danceStyle = style
        }
        setBeatPeriod(bpm)
    }

    function stopDancing() {
        if (state !== "dancing" && baseState !== "dancing") {
            return
        }
        danceMetronome.stop()
        setBaseState("idle")
    }

    function danceBeat(strength, synthetic) {
        if (state !== "dancing" || paused || dragging) {
            return
        }
        if (synthetic) {
            fakeBeats++
        } else {
            fakeBeats = 0
            danceMetronome.interval = beatMs * 1.7
            danceMetronome.restart()
        }
        danceCount++

        // Sway is a slow move: at faster tempos it leans on every other beat.
        // Decide that first, so a skipped beat neither cuts the lean short nor
        // flips the side (which would leave it leaning the same way forever).
        if (danceStyle === "sway" && beatMs < 520 && danceCount % 2 === 0) {
            return
        }

        danceStrength = clamp(strength, 0.2, 1)
        danceSide = -danceSide

        bounceAnim.stop()
        headbangAnim.stop()
        swayAnim.stop()
        footworkAnim.stop()

        if (danceStyle === "sway") {
            swayAnim.restart()
        } else if (danceStyle === "headbang") {
            headbangAnim.restart()
        } else if (danceStyle === "footwork") {
            footworkAnim.restart()
        } else {
            bounceAnim.restart()
        }
    }
    function setWorking(active) {
        if (paused || dragging) {
            return
        }
        if (active) {
            setBaseState("working")
        } else if (baseState === "working") {
            setBaseState("idle")
        }
    }

    function setPaused(value) {
        paused = value
        restTimer.stop()
        eatTimer.stop()
        stopActions()
        isTransient = false
        actionName = ""
        if (value) {
            allowIdle = false
            baseState = "sitting"
            state = "sitting"
            didChangeState("sitting")
        } else {
            allowIdle = true
            baseState = "idle"
            state = "idle"
            didChangeState("idle")
        }
    }

    function setCharm(level) {
        charm = level
    }

    function beginDrag() {
        stopActions()
        restTimer.stop()
        eatTimer.stop()
        isTransient = false
        actionName = ""
        baseState = "idle"
        dragging = true
        state = "dragging"
        didChangeState("dragging")
    }

    function endDrag() {
        if (!dragging) {
            return
        }
        dragging = false
        state = baseState
        landAnim.restart()
        didChangeState(state)
    }

    function setDragLean(value) {
        pose.dragLean = clamp(value, -12, 12)
    }

    function lookAt(dx, dy) {
        if (dragging || isTransient || state === "sleeping") {
            return
        }
        cursorNear = true
        pose.pupilX = clamp(dx, -1, 1) * 2.8
        pose.pupilY = clamp(dy, -1, 1) * 2
        if (state === "idle" || state === "sitting") {
            pose.headTilt = clamp(dx, -1, 1) * (state === "sitting" ? 4 : 5)
            pose.earLift = Math.max(pose.earLift, 0.42)
        }
    }

    function stopLooking() {
        cursorNear = false
        if (dragging || isTransient || state === "sleeping") {
            return
        }
        relaxLookAnim.restart()
    }

    Component.onCompleted: {
        blinkTimer.start()
        earTimer.start()
    }
}
