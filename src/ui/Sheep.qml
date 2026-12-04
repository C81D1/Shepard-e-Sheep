import QtQuick
import QtQuick.Window
import "components"

Window {
    id: window

    readonly property int baseWidth: 240
    readonly property int menuWidth: 178
    readonly property int baseHeight: 200
    readonly property int sheepFoot: 191
    readonly property int bubbleSpace: 84
    readonly property int footOffset: bubbleSpace + sheepFoot
    readonly property int groundInset: 8
    readonly property int taskbarInset: Math.max(0, Screen.height - Screen.desktopAvailableHeight)

    // Global visual scale. 0.75 keeps the pixel grid crisp: the art's 4px
    // cells land on exactly 3px. Change this to resize the whole sheep.
    readonly property real uiScale: 0.75

    property bool ready: false
    property bool menuOpen: false
    property bool menuOnLeft: true
    property bool notebookOpen: false
    property bool ledgerOpen: false
    readonly property bool panelOpen: notebookOpen || ledgerOpen
    property bool paused: false
    property bool isDragging: false
    property point dragStartScene: Qt.point(0, 0)
    property real dragStartX: 0
    property real dragStartY: 0
    property real dragLastGX: 0
    property real dragLastGY: 0
    property double dragLastT: 0
    property real dragVX: 0
    property real dragVY: 0

    // Personality state for wandering. Energy drains on long trips and comes
    // back with rest; home is wherever the user last put the sheep down.
    property real energy: 0.7
    property real homeX: 0
    property real homeY: 0
    property string lastKind: "stroll"

    property string bubbleText: ""
    property string bubbleKind: "info"
    property bool bubbleShown: false
    property var bubbleQueue: []
    property double lastBubbleAt: 0
    // Buttons in the current bubble: [{ id, label, primary }].
    property var bubbleActions: []

    readonly property var chatterLines: [
        "Hmm. Something's a little messy.",
        "I've been keeping an eye on things.",
        "All tidy!",
        "I found something interesting.",
        "I'll leave that one to you.",
        "Quiet day. I don't mind.",
        "I had a little wander earlier.",
        "Everything looks in order.",
        "I'll be right here if you need me."
    ]
    readonly property var petLines: [
        "That's nice.",
        "Oh, hello.",
        "Hehe.",
        "Thanks for that.",
        "I like being noticed."
    ]
    readonly property var curiousLines: [
        "Hmm? What's this?",
        "Oh? Something there?",
        "What are you up to?"
    ]
    readonly property var wakeLines: [
        "Oh! I was dreaming.",
        "Mmh? I'm awake.",
        "Hello again."
    ]
    readonly property var napLines: [
        "Going for a little nap.",
        "Just resting my eyes.",
        "Wake me if anything comes up."
    ]
    readonly property var helpLines: [
        "Point me at a folder and I'll tidy up.",
        "I can watch a folder for you.",
        "What should I look at?",
        "Show me where the mess is."
    ]
    readonly property var taskLines: [
        "All done.",
        "Sorted that out.",
        "Tidied up nicely.",
        "That's taken care of.",
        "Done and dusted."
    ]

    signal openShepardRequested()
    signal activityRequested()
    signal settingsRequested()
    signal helpRequested()
    // Ask the backend to start or stop listening to the computer's audio.
    signal musicListeningChanged(bool listening)

    // ---- music ----------------------------------------------------------
    // ---- permission level (the collar charm) -----------------------------
    // The C++ Backend owns the level and its rules (src/security/
    // PermissionPolicy). This window is the only QML that talks to it: the pet,
    // Shepard and Settings all read window.charm and change it through
    // setCharm(). Without the C++ host (tools/run_preview.py) a local value
    // stands in, starting at "observe".
    property string localCharm: "observe"
    // qmllint disable unqualified
    readonly property bool hasBackend: typeof Backend !== "undefined" && Backend !== null
    readonly property string charm: hasBackend ? Backend.charm : localCharm
    // The data the Shepard, Notebook and Ledger windows show. null without the
    // C++ host; the windows then show their empty states.
    readonly property var store: hasBackend ? Backend : null

    function setCharm(level) {
        if (hasBackend) {
            Backend.setCharm(level)   // validates; ignores unknown levels
        } else {
            localCharm = level
        }
    }
    // qmllint enable unqualified

    // ---- music ----------------------------------------------------------
    // Off until the user turns it on. The backend helper (eSheepAudio) sends
    // one JSON line per message to musicMessage(); see docs/UI_INTEGRATION.md.
    property bool musicEnabled: false
    property string musicStyle: ""
    property double musicSince: 0
    property double musicQuietUntil: 0
    property string musicCandidate: ""
    property double musicCandidateSince: 0
    property double lastMusicLineAt: 0
    property real musicBpm: 0
    property real sEnergy: 0
    property real sBass: 0
    property real sBright: 0
    readonly property int musicStartDelay: 1500
    readonly property int musicSwitchDelay: 2500

    readonly property var musicStartLines: ({
        headbang: ["Now we're talking.", "Oh, turn it up a notch.", "Hold my wool."],
        sway: ["Ahh, nice and easy.", "Oh, that's lovely.", "Mmm. Don't mind me."],
        footwork: ["Cha-cha-cha.", "I can't sit still for this.", "Ooh, feet, do your thing."],
        bounce: ["Ooh, a groove.", "I know this one. Sort of.", "Hup, hup."]
    })
    readonly property var musicEndLines: [
        "That was fun.",
        "Aw, is that it?",
        "Phew. Where was I?"
    ]

    width: (baseWidth + (menuOpen ? menuWidth : 0)) * uiScale
    height: (bubbleSpace + baseHeight) * uiScale
    color: "transparent"
    visible: ready
    title: "eSheep Shepard"
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool | Qt.NoDropShadowWindowHint

    function clamp(value, minimum, maximum) {
        return Math.max(minimum, Math.min(maximum, value))
    }

    function pick(list) {
        return list[Math.floor(Math.random() * list.length)]
    }

    // ---- speech bubbles -------------------------------------------------
    // One bubble at a time, a small queue, and a floor on how often the
    // sheep talks on its own so it never becomes chatter.
    readonly property int bubbleGap: 22000
    readonly property int bubbleQueueMax: 2

    function say(text, kind, duration) {
        if (!ready || !text || text.length === 0) {
            return
        }
        var entry = { text: text, kind: kind || "info", duration: duration || 4200 }
        if (bubbleShown) {
            if (bubbleQueue.length < bubbleQueueMax) {
                bubbleQueue.push(entry)
            }
            return
        }
        if (kind === "info" && Date.now() - lastBubbleAt < bubbleGap) {
            if (bubbleQueue.length < bubbleQueueMax) {
                bubbleQueue.push(entry)
            }
            return
        }
        presentBubble(entry)
    }

    function presentBubble(entry) {
        bubbleText = entry.text
        bubbleKind = entry.kind
        bubbleActions = entry.actions || []
        bubbleShown = true
        lastBubbleAt = Date.now()
        bubbleTimer.interval = entry.duration
        bubbleTimer.restart()
    }

    function hideBubble() {
        if (!bubbleShown) {
            return
        }
        bubbleShown = false
        // An expired or dismissed help bubble is never an answer.
        helpIndex = -1
        bubbleClearTimer.restart()
    }

    function nextBubble() {
        if (bubbleQueue.length === 0 || !ready || menuOpen || isDragging) {
            return
        }
        presentBubble(bubbleQueue.shift())
    }

    function maybeChatter() {
        if (!ready || paused || menuOpen || panelOpen || isDragging) {
            return
        }
        if (sheep.isTransient || sheep.isMoving || sheep.isSleeping || sheep.cursorNear) {
            return
        }
        if (sheep.state !== "idle" && sheep.state !== "sitting") {
            return
        }
        if (Math.random() < 0.5) {
            return
        }
        say(pick(chatterLines), "info", 4600)
    }

    // Public hooks for the backend / other systems.
    function taskCompleted(summary) {
        if (!ready) {
            return
        }
        inactivityTimer.restart()
        stopWander()
        sheep.celebrate()
        say((summary && summary.length > 0) ? summary : pick(taskLines), "happy", 4600)
    }

    // ---- "Let me help" ---------------------------------------------------
    // The backend ranks what needs attention (Backend.helpOptions()). The
    // bubble names one item with a button and stays up a while (longer while
    // the pointer is on it). Clicking the sheep moves on to the next item
    // without answering the current one. Each answer re-checks the item first.
    property var helpItems: []
    property int helpIndex: -1
    readonly property bool helpActive: helpIndex >= 0 && bubbleShown && bubbleActions.length > 0
    readonly property int actionBubbleDuration: 15000

    function offerHelp() {
        if (!ready) {
            return
        }
        inactivityTimer.restart()
        stopWander()
        helpRequested()
        sheep.lookAround()
        if (!store) {
            say(pick(helpLines), "curious", 4200) // preview without a backend
            return
        }
        helpItems = store.helpOptions()
        if (helpItems.length === 0) {
            helpIndex = -1
            presentBubble({ text: "All tidy! Nothing needs me right now.", kind: "happy", duration: 4200 })
            return
        }
        showHelpItem(0)
    }

    function showHelpItem(i) {
        var item = helpItems[i]
        presentBubble({ text: item.text, kind: item.tone || "curious", duration: actionBubbleDuration,
                        actions: [{ id: "show", label: "Show me", primary: true }] })
        helpIndex = i
    }

    // Clicking the sheep during help: the next item, nothing answered.
    function nextHelpItem() {
        if (helpIndex + 1 < helpItems.length) {
            showHelpItem(helpIndex + 1)
        } else {
            helpIndex = -1
            presentBubble({ text: "That's everything for now.", kind: "happy", duration: 3000 })
        }
    }

    function helpStillThere(key) {
        var fresh = store ? store.helpOptions() : []
        for (var i = 0; i < fresh.length; ++i) {
            if (fresh[i].key === key) {
                return true
            }
        }
        return false
    }

    function bubbleAction(id) {
        if (!helpActive) {
            return
        }
        var item = helpItems[helpIndex]
        helpIndex = -1
        if (!helpStillThere(item.key)) {
            presentBubble({ text: "That's changed since I mentioned it, so I'll leave it.", kind: "info", duration: 3200 })
            return
        }
        if (id === "show") {
            hideBubble()
            openShepardWindow(item.page)
            openShepardRequested()
        }
    }

    // ---- music ----------------------------------------------------------
    function setMusicEnabled(value) {
        if (musicEnabled === value) {
            return
        }
        musicEnabled = value
        if (!value) {
            endMusic(false)
        }
        musicListeningChanged(value)
        if (value && ready) {
            say("I'm listening. Play me something.", "curious", 3200)
        }
    }

    // One JSON line from the audio helper: a "beat" or a "feat" (features).
    function musicMessage(line) {
        if (!musicEnabled || !ready) {
            return
        }
        var m
        try {
            m = JSON.parse(line)
        } catch (e) {
            return
        }
        if (m.t === "beat") {
            musicBeat(m.s)
        } else if (m.t === "feat") {
            musicFeatures(m)
        }
    }

    // A rough guess at a dance from the shape of the sound, not a genre
    // detector. The rules live here so they are easy to tune.
    function styleFor(bpm, energy, bass, bright) {
        if (bright < 0.15 && bass < 0.3) {
            return "sway"        // soft and dull: pads, piano, ballads
        }
        if (energy < 0.25) {
            return "sway"        // quiet
        }
        if (bright >= 0.55 && bass < 0.65) {
            return "headbang"    // loud and bright: distorted guitars
        }
        if (bass >= 0.65) {
            return "bounce"      // heavy bass: club, hip-hop
        }
        if (bpm >= 88 && bpm <= 125) {
            return "footwork"    // mid-tempo groove
        }
        return "bounce"
    }

    function canDance() {
        return ready && !paused && !menuOpen && !panelOpen && !isDragging
                && !sheep.isTransient && !sheep.dragging && Date.now() >= musicQuietUntil
    }

    function beginDance(style, bpm) {
        stopWander()
        musicStyle = style
        musicCandidate = ""
        sheep.startDancing(style, bpm)
        var now = Date.now()
        if (now - lastMusicLineAt > 45000) {
            lastMusicLineAt = now
            say(pick(musicStartLines[style]), "happy", 2800)
        }
    }

    function endMusic(withLine) {
        musicSilence.stop()
        musicSince = 0
        musicStyle = ""
        musicCandidate = ""
        if (sheep.isDancing) {
            sheep.stopDancing()
            if (withLine) {
                sheep.yawn()
                if (Math.random() < 0.5) {
                    say(pick(musicEndLines), "happy", 2600)
                }
            }
        }
    }

    function musicFeatures(f) {
        var now = Date.now()
        if (!f.active || f.energy < 0.08) {
            musicSince = 0     // quiet: the silence timer winds the dance down
            return
        }
        musicSilence.restart()
        inactivityTimer.restart()
        if (musicSince === 0) {
            musicSince = now
            sEnergy = f.energy
            sBass = f.bass
            sBright = f.bright
        } else {
            // Smooth, so one odd moment does not flip the style.
            sEnergy += (f.energy - sEnergy) * 0.25
            sBass += (f.bass - sBass) * 0.25
            sBright += (f.bright - sBright) * 0.25
        }
        musicBpm = f.bpm
        var style = styleFor(f.bpm, sEnergy, sBass, sBright)

        // Starting needs a steady pulse, so rain or a fan does not set it off.
        if (sheep.isDancing) {
            sheep.setDanceStyle(musicStyle, f.bpm)
            if (style === musicStyle) {
                musicCandidate = ""
            } else if (style !== musicCandidate) {
                musicCandidate = style
                musicCandidateSince = now
            } else if (now - musicCandidateSince >= musicSwitchDelay) {
                musicStyle = style
                musicCandidate = ""
                sheep.setDanceStyle(style, f.bpm)
            }
        } else if (now - musicSince >= musicStartDelay && f.bpm >= 50 && canDance()) {
            beginDance(style, f.bpm)
        }
    }

    function musicBeat(strength) {
        if (!musicEnabled || !sheep.isDancing) {
            return
        }
        sheep.danceBeat(strength > 0 ? strength : 0.6, false)
    }
    function takeNap() {
        if (!ready) {
            return
        }
        inactivityTimer.restart()
        stopWander()
        musicQuietUntil = Date.now() + 120000
        endMusic(false)
        sheep.sleep()
        say(pick(napLines), "info", 3000)
    }

    function screenLeft() {
        return Screen.virtualX
    }

    function screenTop() {
        return Screen.virtualY
    }

    function screenRight() {
        return Screen.virtualX + Screen.width
    }

    function groundY() {
        return screenTop() + Screen.height - taskbarInset - groundInset - footOffset * uiScale
    }

    function minX() { return screenLeft() + 10 }
    function maxX() { return screenRight() - baseWidth * uiScale - 10 }
    function minY() { return screenTop() + 6 }
    function maxY() { return groundY() }

    function rand(a, b) {
        return a + Math.random() * (b - a)
    }

    // Prefers the ground, but now and then explores higher up the screen.
    function lowY() {
        return minY() + Math.pow(Math.random(), 0.55) * (maxY() - minY())
    }

    // Where the sheep fancies going next. Each kind of trip has its own
    // character, and its own way of ending (see arrivalAction).
    function pickDestination() {
        var x0 = window.x
        var y0 = window.y
        var lo = minX()
        var hi = maxX()
        var top = minY()
        var bottom = maxY()
        var roll = Math.random()
        var dest = { kind: "stroll", x: x0, y: y0, run: false }
        var reach, dir, side, midX, midY
        var homeDist = Math.sqrt((homeX - x0) * (homeX - x0) + (homeY - y0) * (homeY - y0))
        // Already home? Then that slot is just another amble, not an edge trip.
        if (roll >= 0.30 && roll < 0.50 && homeDist <= 140) {
            roll = roll - 0.30
        }

        if (roll < 0.30) {
            // A lazy amble: mostly sideways, drifting a little up or down.
            reach = 70 + energy * 150
            dir = Math.random() < 0.5 ? -1 : 1
            dest.x = x0 + dir * rand(0.4, 1) * reach
            dest.y = y0 + rand(-0.5, 0.5) * reach * 0.6
        } else if (roll < 0.50 && homeDist > 140) {
            // Drifts back to the spot you last put it down.
            dest.kind = "home"
            dest.x = homeX + rand(-40, 40)
            dest.y = homeY + rand(-25, 25)
        } else if (roll < 0.66) {
            // Likes the edges of the screen.
            dest.kind = "edge"
            side = Math.floor(Math.random() * 4)
            if (side === 0) {
                dest.x = lo
                dest.y = lowY()
            } else if (side === 1) {
                dest.x = hi
                dest.y = lowY()
            } else if (side === 2) {
                dest.x = rand(lo, hi)
                dest.y = top
            } else {
                dest.x = rand(lo, hi)
                dest.y = bottom
            }
        } else if (roll < 0.74) {
            // Curls up in a corner, usually a bottom one.
            dest.kind = "corner"
            dest.x = Math.random() < 0.5 ? lo : hi
            dest.y = Math.random() < 0.65 ? bottom : top
        } else if (roll < 0.88 && energy > 0.45) {
            // Zoomies: a sprint to the far side of the screen, corner to corner.
            dest.kind = "diagonal"
            dest.run = true
            midX = (lo + hi) / 2
            midY = (top + bottom) / 2
            dest.x = x0 < midX ? rand(midX + (hi - midX) * 0.5, hi) : rand(lo, midX - (midX - lo) * 0.5)
            dest.y = y0 < midY ? rand(midY + (bottom - midY) * 0.5, bottom) : rand(top, midY - (midY - top) * 0.5)
        } else {
            dest.kind = "far"
            dest.x = rand(lo, hi)
            dest.y = lowY()
        }

        dest.x = clamp(dest.x, lo, hi)
        dest.y = clamp(dest.y, top, bottom)
        return dest
    }

    // Moves the window in x and y together, so the sheep can go in any
    // direction, diagonals included. Returns false if there is nowhere to go.
    function startMove(tx, ty, speed, curve, kind, minMs) {
        var dx = tx - window.x
        var dy = ty - window.y
        var dist = Math.sqrt(dx * dx + dy * dy)
        if (dist < 2) {
            return false
        }
        moveAnim.stop()
        moveAnim.kind = kind
        moveAnim.curve = curve
        moveAnim.duration = Math.max(minMs, dist / speed * 1000)
        moveX.to = tx
        moveY.to = ty
        moveAnim.restart()
        return true
    }

    function stopWander() {
        if (moveAnim.running && moveAnim.kind === "walk") {
            moveAnim.stop()
        }
        arriveTimer.stop()
        if (sheep.state === "walking" || sheep.state === "running") {
            sheep.setBaseState("idle")
        }
    }

    function maybeWander() {
        if (!ready || paused || menuOpen || panelOpen || isDragging) {
            return
        }
        if (sheep.cursorNear || sheep.isTransient || sheep.isMoving || sheep.isSleeping) {
            return
        }
        if (sheep.state !== "idle" && sheep.state !== "sitting") {
            return
        }
        // A little lazy: sometimes it just stays where it is.
        if (Math.random() < 0.25) {
            return
        }
        // Tired: sits down for a rest instead of setting off.
        if (energy < 0.18) {
            sheep.setBaseState("sitting")
            energy = Math.min(1, energy + 0.1)
            return
        }
        var dest = pickDestination()
        var dx = dest.x - window.x
        var dy = dest.y - window.y
        var dist = Math.sqrt(dx * dx + dy * dy)
        if (dist < 28) {
            return
        }
        lastKind = dest.kind
        energy = Math.max(0, energy - dist / 2600)
        if (Math.abs(dx) > 6) {
            sheep.facingRight = dx > 0
        }
        if (dest.run) {
            sheep.run()
        } else {
            sheep.walk()
        }
        startMove(dest.x, dest.y, dest.run ? 110 : 46, Easing.InOutSine, "walk", 500)
        // Big trips tire it out, so the next one is a while away.
        if (dest.run || dest.kind === "corner") {
            wanderTimer.interval = 15000 + Math.random() * 9000
        }
    }

    function moveFinished() {
        if (moveAnim.kind === "walk") {
            if (sheep.state === "walking" || sheep.state === "running") {
                sheep.setBaseState("idle")
            }
            arriveTimer.restart()
        } else {
            inactivityTimer.restart()
        }
    }

    // How a trip ends depends on where it went.
    function arrivalAction() {
        if (!ready || paused || menuOpen || panelOpen || isDragging
                || sheep.isSleeping || sheep.isTransient || sheep.isMoving) {
            return
        }
        var r = Math.random()
        if (lastKind === "corner") {
            sheep.setBaseState("sitting")
            if (r < 0.3) {
                say("Cosy corner.", "info", 3000)
            }
        } else if (lastKind === "edge") {
            if (r < 0.5) {
                sheep.lookAround()
            } else if (r < 0.8) {
                sheep.setBaseState("sitting")
            } else {
                sheep.sniff()
            }
        } else if (lastKind === "home") {
            if (r < 0.5) {
                sheep.yawn()
            } else {
                sheep.setBaseState("sitting")
            }
        } else if (lastKind === "diagonal") {
            if (r < 0.55) {
                sheep.yawn()
            } else {
                sheep.setBaseState("sitting")
            }
            if (r > 0.85) {
                say("Phew. That was a good one.", "info", 3000)
            }
        } else {
            if (r < 0.3) {
                sheep.setBaseState("eating")
            } else if (r < 0.55) {
                sheep.sniff()
            } else if (r < 0.8) {
                sheep.lookAround()
            }
        }
    }
    function lookFromCursor(x, y) {
        if (sheep.isSleeping || sheep.dragging) {
            return
        }
        sheep.lookAt((x - 110) / 90, (y - 80) / 90)
    }

    function lookAtMenu(action) {
        if (!menuOpen) {
            return
        }
        sheep.lookAt(menuOnLeft ? -0.85 : 0.85, -0.2)
    }

    function petSheep() {
        if (!ready) {
            return
        }
        if (helpActive) {
            inactivityTimer.restart()
            nextHelpItem()
            return
        }
        inactivityTimer.restart()
        stopWander()
        if (sheep.isSleeping) {
            sheep.wake()
            say(pick(wakeLines), "curious", 2600)
            return
        }
        var roll = Math.random()
        if (roll < 0.6) {
            sheep.pet()
            if (Math.random() < 0.4) {
                say(pick(petLines), "happy", 2400)
            }
        } else if (roll < 0.8) {
            sheep.confused()
            say(pick(curiousLines), "curious", 2600)
        } else if (roll < 0.92) {
            sheep.celebrate()
            say("Hehe.", "happy", 2200)
        } else {
            sheep.alert()
            say("Everything's fine. I checked.", "info", 2800)
        }
    }

    function openMenu() {
        if (menuOpen || isDragging || !ready) {
            return
        }
        stopWander()
        sheep.allowIdle = false
        hideBubble()
        bubbleQueue = []
        var leftSpace = window.x - Screen.virtualX
        var rightSpace = Screen.virtualX + Screen.width - (window.x + baseWidth * uiScale)
        menuOnLeft = leftSpace >= rightSpace
        if (menuOnLeft) {
            window.x -= menuWidth * uiScale
            if (window.x < Screen.virtualX) {
                window.x = Screen.virtualX
            }
        }
        menuOpen = true
        inactivityTimer.restart()
    }

    function closeMenu() {
        if (!menuOpen) {
            return
        }
        if (menuOnLeft) {
            window.x += menuWidth * uiScale
        }
        menuOpen = false
        sheep.allowIdle = !paused
        sheep.stopLooking()
        inactivityTimer.restart()
    }

    function toggleMenu() {
        if (menuOpen) {
            closeMenu()
        } else {
            openMenu()
        }
    }

    function setPaused(value) {
        if (paused === value) {
            return
        }
        paused = value
        stopWander()
        sheep.setPaused(value)
        inactivityTimer.restart()
    }

    // Let go: the sheep carries on a little with the throw, then eases to a
    // stop inside the screen. Wherever it ends up becomes its new "home".
    function finishDrop() {
        var throwX = clamp(dragVX * 0.2, -260, 260)
        var throwY = clamp(dragVY * 0.2, -260, 260)
        var tx = clamp(window.x + throwX, screenLeft(), screenRight() - baseWidth * uiScale)
        var ty = clamp(window.y + throwY, screenTop(), groundY())
        dragVX = 0
        dragVY = 0
        homeX = tx
        homeY = ty
        startMove(tx, ty, 700, Easing.OutCubic, "settle", 240)
        inactivityTimer.restart()
    }
    // ---- panels ---------------------------------------------------------
    // Opening a panel leashes the sheep: it stops wandering, settles down and
    // stops talking until you close the panel again.
    function openNotebook() {
        stopWander()
        hideBubble()
        sheep.setBaseState("sitting")
        notebookOpen = true
        settingsRequested()
    }

    function openLedger() {
        stopWander()
        hideBubble()
        sheep.setBaseState("sitting")
        ledgerOpen = true
        activityRequested()
    }

    function closePanels() {
        notebookOpen = false
        ledgerOpen = false
        inactivityTimer.restart()
    }

    // page: optional Shepard page to open on (2 Files, 3 System, 4 Security).
    function openShepardWindow(page) {
        if (page !== undefined && page >= 0) {
            shepard.currentIndex = page
        }
        shepard.x = Screen.virtualX + (Screen.width - shepard.width) / 2
        shepard.y = Screen.virtualY + (Screen.height - shepard.height) / 2
        shepard.show()
        shepard.requestActivate()
        say(pick(["Come in, come in.", "Mind the wool.", "Kettle's on."]), "happy", 2600)
    }

    function panelX(panelWidth) {
        return clamp(window.x - panelWidth + 70, 8, Math.max(8, Screen.width - panelWidth - 8))
    }

    function panelY(panelHeight) {
        return clamp(window.y - panelHeight + 250, 8, Math.max(8, Screen.height - panelHeight - 8))
    }

    function handleMenuAction(action) {
        closeMenu()
        inactivityTimer.restart()
        if (action === "open") {
            openShepardWindow()
            openShepardRequested()
        } else if (action === "help") {
            offerHelp()
        } else if (action === "activity") {
            openLedger()
        } else if (action === "settings") {
            openNotebook()
        } else if (action === "nap") {
            takeNap()
        } else if (action === "exit") {
            Qt.quit()
        }
    }

    Component.onCompleted: {
        window.x = screenRight() - baseWidth * uiScale - 36
        window.y = groundY()
        window.homeX = window.x
        window.homeY = window.y
        window.ready = true
        inactivityTimer.start()
    }

    Item {
        id: stage
        width: window.baseWidth + (window.menuOpen ? window.menuWidth : 0)
        height: window.bubbleSpace + window.baseHeight
        scale: window.uiScale
        transformOrigin: Item.TopLeft

        MouseArea {
            anchors.fill: parent
            z: 0
            enabled: window.menuOpen
            acceptedButtons: Qt.AllButtons
            onClicked: window.closeMenu()
        }

        PetalMenu {
            id: menu
            z: 20
            width: window.menuWidth
            x: window.menuOnLeft ? 8 : stage.width - width - 8
            y: stage.height - height
            opened: window.menuOpen
            visible: window.menuOpen || opacity > 0
            opacity: window.menuOpen ? 1 : 0

            Behavior on opacity {
                NumberAnimation { duration: 120 }
            }

            onActionTriggered: (action) => window.handleMenuAction(action)
            onPetalHovered: (action) => window.lookAtMenu(action)
        }

        Item {
            id: sheepHit
            z: 10
            x: window.menuOnLeft ? stage.width - width - 10 : 10
            y: window.bubbleSpace
            width: 220
            height: 200

            SheepCharacter {
                id: sheep
                anchors.fill: parent
                charm: window.charm
            }

            HoverHandler {
                id: sheepHover
                cursorShape: window.isDragging ? Qt.ClosedHandCursor : Qt.OpenHandCursor

                onPointChanged: {
                    if (!hovered || !window.ready || window.isDragging) {
                        return
                    }
                    window.lookFromCursor(point.position.x, point.position.y)
                }

                onHoveredChanged: {
                    if (hovered) {
                        inactivityTimer.restart()
                        if (sheep.isSleeping) {
                            sheep.wake()
                        }
                    } else {
                        sheep.stopLooking()
                    }
                }
            }

            DragHandler {
                id: dragHandler
                target: null
                acceptedButtons: Qt.LeftButton
                dragThreshold: 3

                onActiveChanged: {
                    if (active) {
                        if (window.menuOpen) {
                            window.closeMenu()
                        }
                        window.stopWander()
                        moveAnim.stop()
                        // Follow the cursor in screen coordinates. Scene
                        // coordinates move with the window, which made the
                        // sheep chase its own tail and feel sticky.
                        const press = sheepHit.mapToGlobal(centroid.pressPosition.x, centroid.pressPosition.y)
                        const now = sheepHit.mapToGlobal(centroid.position.x, centroid.position.y)
                        window.dragStartScene = Qt.point(press.x, press.y)
                        window.dragStartX = window.x
                        window.dragStartY = window.y
                        window.dragLastGX = now.x
                        window.dragLastGY = now.y
                        window.dragLastT = Date.now()
                        window.dragVX = 0
                        window.dragVY = 0
                        window.isDragging = true
                        sheep.beginDrag()
                        inactivityTimer.restart()
                    } else if (window.isDragging) {
                        window.isDragging = false
                        sheep.endDrag()
                        window.finishDrop()
                    }
                }

                onCentroidChanged: {
                    if (!active) {
                        return
                    }
                    var g = sheepHit.mapToGlobal(centroid.position.x, centroid.position.y)
                    window.x = window.dragStartX + g.x - window.dragStartScene.x
                    window.y = window.dragStartY + g.y - window.dragStartScene.y
                    var t = Date.now()
                    var dt = Math.max(8, t - window.dragLastT)
                    window.dragVX = window.dragVX * 0.55 + ((g.x - window.dragLastGX) / dt * 1000) * 0.45
                    window.dragVY = window.dragVY * 0.55 + ((g.y - window.dragLastGY) / dt * 1000) * 0.45
                    window.dragLastGX = g.x
                    window.dragLastGY = g.y
                    window.dragLastT = t
                }
            }
            TapHandler {
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                gesturePolicy: TapHandler.DragThreshold

                onTapped: (eventPoint, button) => {
                    if (window.isDragging) {
                        return
                    }
                    if (button === Qt.RightButton) {
                        window.toggleMenu()
                    } else {
                        if (window.menuOpen) {
                            window.closeMenu()
                        }
                        window.petSheep()
                    }
                }
            }
        }

        SpeechBubble {
            id: bubble
            z: 30
            x: Math.max(8, Math.min(stage.width - width - 8, sheepHit.x + 110 - width / 2))
            y: Math.max(2, window.bubbleSpace - height)
            text: window.bubbleText
            kind: window.bubbleKind
            shown: window.bubbleShown
            actions: window.bubbleActions
            maxWidth: window.bubbleActions.length > 0 ? 224 : 208
            onActionClicked: (id) => window.bubbleAction(id)
            // Stay up while the pointer is on it; a little longer after.
            onHoveredChanged: {
                if (bubble.hovered) {
                    bubbleTimer.stop()
                } else if (window.bubbleShown) {
                    bubbleTimer.interval = window.bubbleActions.length > 0 ? 6000 : 2000
                    bubbleTimer.restart()
                }
            }
        }
    }

    Settings {
        id: notebook
        visible: window.notebookOpen
        x: window.panelX(width)
        y: window.panelY(height)
        onClosing: window.notebookOpen = false
        onWantsClose: window.notebookOpen = false
        charm: window.charm
        onCharmPicked: (level) => window.setCharm(level)
        store: window.store
    }

    ActivityHistory {
        id: ledger
        visible: window.ledgerOpen
        x: window.panelX(width)
        y: window.panelY(height)
        onClosing: window.ledgerOpen = false
        onWantsClose: window.ledgerOpen = false
        store: window.store
    }

    Shepard {
        id: shepard
        visible: false
        musicOn: window.musicEnabled
        onMusicToggled: (on) => window.setMusicEnabled(on)
        charm: window.charm
        store: window.store
        onCharmPicked: (level) => window.setCharm(level)
        onNotebookRequested: window.openNotebook()
    }

    // One animation drives both axes so the sheep can walk in any direction.
    ParallelAnimation {
        id: moveAnim

        property string kind: "walk"
        property int duration: 1000
        property int curve: Easing.InOutSine

        NumberAnimation {
            id: moveX
            target: window
            property: "x"
            duration: moveAnim.duration
            easing.type: moveAnim.curve
        }

        NumberAnimation {
            id: moveY
            target: window
            property: "y"
            duration: moveAnim.duration
            easing.type: moveAnim.curve
        }

        onFinished: window.moveFinished()
    }

    Timer {
        id: arriveTimer
        interval: 380
        repeat: false
        onTriggered: window.arrivalAction()
    }

    // Lean follows how fast the sheep is being carried, and relaxes when it
    // is held still.
    Timer {
        id: dragSettle
        interval: 33
        repeat: true
        running: window.isDragging

        onTriggered: {
            window.dragVX *= 0.82
            window.dragVY *= 0.82
            sheep.setDragLean(window.clamp(window.dragVX * 0.012, -12, 12))
        }
    }

    // Rest restores energy, and sleeping restores more.
    Timer {
        id: energyTimer
        interval: 12000
        repeat: true
        running: window.ready

        onTriggered: window.energy = Math.min(1, window.energy + (sheep.isSleeping ? 0.12 : 0.03))
    }
    Timer {
        id: wanderTimer
        interval: 9000
        repeat: true
        running: window.ready && !window.paused && !window.menuOpen && !window.panelOpen && !window.isDragging

        onTriggered: {
            interval = 8500 + Math.random() * 9000
            window.maybeWander()
        }
    }

    Timer {
        id: inactivityTimer
        interval: 80000
        repeat: false

        onTriggered: {
            if (window.ready && !window.paused && !window.menuOpen && !window.panelOpen
                    && !window.isDragging && !sheep.cursorNear && !sheep.isTransient && !sheep.isMoving) {
                window.stopWander()
                sheep.sleep()
            } else {
                restart()
            }
        }
    }

    Timer {
        id: bubbleTimer
        repeat: false

        onTriggered: {
            window.hideBubble()
            nextBubbleTimer.restart()
        }
    }

    // No music news for a few seconds means the music has stopped.
    Timer {
        id: musicSilence
        interval: 3000
        repeat: false
        onTriggered: window.endMusic(true)
    }
    Timer {
        id: nextBubbleTimer
        interval: 320
        onTriggered: window.nextBubble()
    }

    Timer {
        id: bubbleClearTimer
        interval: 220

        onTriggered: {
            if (!window.bubbleShown) {
                window.bubbleText = ""
                window.bubbleActions = []
            }
        }
    }

    Timer {
        id: chatterTimer
        repeat: true
        running: window.ready && !window.paused && !window.menuOpen && !window.panelOpen && !window.isDragging
        interval: 60000

        onTriggered: {
            interval = 60000 + Math.random() * 120000
            window.maybeChatter()
        }
    }

    // One quiet hello shortly after launch.
    Timer {
        id: greetTimer
        interval: 2600
        repeat: false
        running: window.ready

        onTriggered: {
            sheep.lookAround()
            window.say(window.pick([
                "Hello again.",
                "I'm back on watch.",
                "Everything's in order."
            ]), "info", 3600)
        }
    }

    Shortcut {
        sequence: "Escape"
        enabled: window.menuOpen || window.panelOpen
        onActivated: {
            if (window.menuOpen) {
                window.closeMenu()
            } else {
                window.closePanels()
            }
        }
    }
}
