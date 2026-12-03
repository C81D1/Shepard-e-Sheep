# eSheep Shepard — UI / Backend Integration Contract

This document describes exactly what the C++ backend needs to connect to in order
to drive the eSheep Shepard frontend. It is derived from the QML as it exists
today — every signal, function, property and data shape listed here is real.

**Status (Phase 6).** This contract was written when the frontend held
demonstration arrays. Those arrays are gone: since Phase 3 every list is a
`QVariantList` property on the C++ `Backend`, and since Phases 4 and 5 the
buttons call real operations (file moves on a worker thread, undo, learning,
rule import, the Kiro handoff). Sections below that talk about "demo data to
replace" describe that original plan; the property names and key shapes they
list are still the ones the QML reads. Since Phase 8 the system and security
lists (`flaggedItems`, `statusRows`, `storageBreakdown`, `healthNotes`,
`storage`, `healthScore`, plus the new `startupApps`) are filled by each scan,
and `suggestions`, `noticed` and `activitySummary` are built from them and the
database. `dismissFlag(i)` and `setAsideFlag(i)` act on `flaggedItems`.

---

## 1. Architecture at a glance

```
QQmlApplicationEngine  ── loads ──►  qrc:/Sheep.qml        (root = the desktop pet Window)
        │
        └─ context property "Backend"  ──►  Backend (C++, src/Backend.*)

Sheep.qml (root Window, the always-on-top pet)
   ├── SheepCharacter  (qrc:/components/SheepCharacter.qml)  the animated character
   ├── PetalMenu        (right-click context menu)
   ├── SpeechBubble     (personality messages)
   └── instantiates:
         Shepard.qml        (qrc:/Shepard.qml)        the main app window ("Open Shepard")
         Settings.qml       (qrc:/Settings.qml)       "The Notebook" pop-out panel
         ActivityHistory.qml (qrc:/ActivityHistory.qml) "The Ledger" pop-out panel
```

- **Root object** loaded by the engine is `Sheep.qml`. `engine.rootObjects().first()`
  is that Window — this is the object C++ talks to for pet-level control.
- `Shepard.qml`, `Settings.qml`, `ActivityHistory.qml` are separate `Window`s
  instantiated *by* `Sheep.qml` and shown on demand. They are reached through the
  root (see §5, §6), not loaded directly by the engine.
- All UI is Qt 6 Quick/QML. The C++ side is the host (`src/main.cpp`), `Backend`
  (`src/Backend.*`), `MusicBridge` and the `eSheepAudio` helper, and the
  `eSheepCore` library (`src/core`, `filesystem`, `intelligence`, `memory`,
  `security`). Only `Sheep.qml` touches `Backend`; it passes it to the other
  windows as `store`.

---

## 2. How the C++ host wires today (the template to extend)

`src/main.cpp` currently does four things — copy this pattern for new wiring:

```cpp
Backend backend;
engine.rootContext()->setContextProperty("Backend", &backend);      // ① QML sees "Backend"

engine.load(QUrl("qrc:/Sheep.qml"));
QObject *root = engine.rootObjects().constFirst();

// ② QML signals  ->  C++ slots   (pet -> backend)
QObject::connect(root, SIGNAL(openShepardRequested()), &backend, SLOT(handleOpenShepard()));
QObject::connect(root, SIGNAL(activityRequested()),    &backend, SLOT(handleActivity()));
QObject::connect(root, SIGNAL(settingsRequested()),    &backend, SLOT(handleSettings()));
QObject::connect(root, SIGNAL(helpRequested()),        &backend, SLOT(handleHelp()));

// ③ C++ signal  ->  QML function   (backend -> pet)
QObject::connect(&backend, &Backend::taskFinished, root,
    [root](const QString &summary) {
        QMetaObject::invokeMethod(root, "taskCompleted",
            Q_ARG(QVariant, QVariant(summary)));
    });
```

Two connection directions matter:
- **Pet → backend:** connect `root`'s signals to backend slots (string-based
  `SIGNAL()/SLOT()` works here; the signals are declared on the root).
- **Backend → pet:** call root functions via `QMetaObject::invokeMethod(root, ...)`,
  or expose backend `Q_INVOKABLE` methods the QML calls directly through the
  `Backend` context object.

> Never touch QML objects from a worker thread. Do file work off the GUI thread,
> then emit a signal received on the GUI thread (`Qt::QueuedConnection`) and let
> that call into QML.

---

## 3. Root contract — `Sheep.qml` (the desktop pet)

### 3.1 Signals emitted by the pet (connect these in C++)

| Signal | When | Backend should…
|---|---|---|
| `openShepardRequested()` | user picks **Open Shepard** in the petal menu | open/focus the main app window (or do nothing — the QML already shows it)
| `activityRequested()` | user picks **Activity** (opens the Ledger panel) | prepare/log activity data
| `settingsRequested()` | user picks **Settings** (opens the Notebook panel) | load settings
| `helpRequested()` | user picks **Let me help** | start a help/assist flow

### 3.2 Functions callable on the root from C++

Call with `QMetaObject::invokeMethod(root, "<fn>", Q_ARG(...))`.

| Function | Effect |
|---|---|
| `taskCompleted(summary : string)` | Sheep celebrates and speaks `summary` (or a default line). **Already wired** from `Backend::taskFinished`. |
| `say(text : string, kind : string, duration : int)` | Show a speech bubble. `kind` ∈ `"info" \| "happy" \| "curious" \| "concerned"` (controls accent colour). `duration` ms, optional. |
| `offerHelp()` | Triggers the "Let me help" flow (emits `helpRequested`, sheep looks around, speaks). |
| `takeNap()` | Sheep goes to sleep and announces it. |
| `setPaused(value : bool)` | Pause/resume wandering and idle animation. |
| `openShepardWindow()` | Show + centre the main app window. |
| `openNotebook()` / `openLedger()` / `closePanels()` | Open/close the pop-out panels. |
| `handleMenuAction(action : string)` | Simulate a petal-menu pick. `action` ∈ `"open" \| "help" \| "activity" \| "settings" \| "nap" \| "exit"`. |
| `petSheep()` | A click on the sheep (varied reaction). |

### 3.3 Root properties (read/write from C++)

| Property | Type | Meaning |
|---|---|---|
| `paused` | bool | Master pause for the pet |
| `menuOpen` `notebookOpen` `ledgerOpen` | bool | Current panel/menu state |
| `bubbleText` `bubbleKind` `bubbleShown` | string/bool | Live bubble state (prefer `say()` over setting these directly) |
| `ready` | bool | Becomes true after first positioning |

### 3.4 Speech-bubble message catalogue (already in QML)

`Sheep.qml` holds arrays the backend can reuse for tone consistency, or override
with `say(text, kind)`: `chatterLines`, `petLines`, `curiousLines`, `wakeLines`,
`napLines`, `helpLines`, `taskLines`. Keep new messages in the same voice — short,
gentle, never chirpy.

---

## 4. The character — `SheepCharacter` (the `sheep` child of `Sheep.qml`)

Reach it as `root->findChild<QObject*>("sheep")` (it has `id: sheep` inside
`Sheep.qml`). Direct character control is rarely needed (`Sheep.qml` wraps it),
but the API exists.

### 4.1 States (read-only `state`)

`idle, walking, running, sleeping, sitting, eating, working, looking, yawning,
sniffing, scratching, celebrating, confused, alert, petting, dragging, waking,
mischief`.

### 4.2 Functions

| Function | Notes |
|---|---|
| `setCharm(level : string)` | `level` ∈ `"observe" \| "suggest" \| "approve" \| "automate"`. Changes the collar/bell (the permission indicator). |
| `setPaused(value : bool)` | Pause idle autonomy + transient animations |
| `setWorking(active : bool)` | "working" state (sheep is busy with a task) |
| `celebrate()` `confused()` `alert()` `pet()` | One-shot reactions |
| `wake()` `sleep()` `sit()` `graze()` `walk()` `run()` | Base-state setters |
| `lookAround()` `yawn()` `sniff()` `scratch()` `mischief()` | Idle micro-behaviours (also fired autonomously) |
| `lookAt(dx : real, dy : real)` `stopLooking()` | Gaze control (`-1..1`) |
| `beginDrag()` `endDrag()` `setDragLean(v : real)` | Drag handling (host-driven) |
| `setBaseState(name : string)` | Force a base state |

### 4.3 Signals / properties of interest

- Signals: `didChangeState(name : string)`, `petRequested()`.
- Properties: `facingRight`, `allowIdle`, `paused`, `cursorNear`, `charm`,
  `baseState`, `actionName`, `isTransient`, `dragging`, `isSleeping`, `isWorking`,
  `isMoving`, `state`.

### 4.4 Autonomy (no backend required)

`SheepCharacter` runs its own `idleTimer` (6–14 s) that, when the sheep is
`idle`/`sitting`, not paused, not dragging, and the cursor is away, calls
`maybeDoSomething()` → randomly `lookAround` / `yawn` / `sniff` / `scratch` /
`sit` / `graze` / `mischief`. **The sheep is alive without interaction by design.**
To suppress it, set `allowIdle = false` or `paused = true`.

---

## 5. The main app — `Shepard.qml` (shown by `openShepardWindow()`)

The Shepard window binds each property below to `store.<name>` (the Backend),
falling back to an empty list without one. The table lists the keys the QML
reads; the Backend adds more keys, as noted.

Extra keys the Backend provides today: `learnedPatterns` also has `id`,
`score`, `examples`, `verdict` (`"observe"|"ask"|"act"`), `canAutomate` and
`automated`; `toTidy` has `id`, `patternId`, `destination`, `paths` and
`score`; `duplicates` has `id`, `keep` and `extras`; `activityLog` has `id` and
`canUndo`. Phase 5 added `gapLog` (`{id, kind, detail, count, when}`),
`pendingImport` and `learningMessage`. Phase 7 added `looseFiles`
(`{id, path, name, type, folder, folderPath}`) and `moveLooseFile(index, folder)`.
Phase 9 added `learnedPatterns` keys `type`, `source`, `destination` and
`accepts`; `setPatternRule(id, fileType, folder)` (returns false and sets
`learningMessage` when it refuses); and `learningGraph`
(`{nodes: [{id, kind, label, detail, x, y, weight, patterns}], edges: [{id,
from, to, kind, weight, patternId}], truncated}`, signalled by
`memoryChanged`). The handoff preview reads `handoffText()` and "Open file"
uses the path `writeHandoff()` returns.

### 5.1 Data properties to populate (exact object shapes)

The QML reads these keys via `modelData.<key>` in `Repeater` delegates, so backend
models/QVariantMaps **must use these exact keys**.

| Property | Shape | Used by |
|---|---|---|
| `learnedPatterns` | `{ from: string, to: string, count: int, confidence: real(0–1), confirmed: bool }` | Intelligence |
| `toTidy` | `{ from: string, desc: string, to: string }` | Files → "Ready to tidy" |
| `duplicates` | `{ a: string, b: string, size: string }` | Files → "Duplicates" |
| `flaggedItems` | `{ name: string, reason: string, detail: string, severity: string }` | Security → "Caught my eye" |
| `activityLog` | `{ time: string, text: string, kind: string, undone: bool }` | Activity → "Today's doings" |
| `statusRows` | `{ label: string, value: string, tone: string }` | Home → "Computer status" |
| `storageBreakdown` | `{ label: string, value: string, tone: string }` | System → Storage |
| `healthNotes` | `{ text: string, tone: string }` | System → "Things to know" |
| `suggestions` | `{ text: string, tone: string }` | Home → Suggestions |
| `recentActions` | `{ time: string, text: string, kind: string }` | Home → Recent actions |
| `noticed` | `string` | Home → "What I've noticed" |
| `lookFor` | `string` | Security → "What I look for" |
| `activitySummary` | `string` | Activity → "While you were away" |
| `healthScore` | `int` (0–100) | System → overall |
| `learningConfidence` | `real` (0–1) | Home → Learning progress |
| `charm` | `string` (`"observe"|"suggest"|"approve"|"automate"`) | Appearance / collar |
| `currentIndex` | `int` | Active nav section |
| `moodIndex` | `int` | Home mood text |

### 5.2 Enum string values the backend MUST emit

The UI maps these to colours via helpers (`toneColor`, `kindColor`,
`recentColor`, `charmColor`). Using any other string falls back to a neutral grey.

- **`tone` / `severity`** (coloured dot): `"pasture"` (good/go), `"slate"`
  (neutral/observe), `"wheat"` (attention/suggest), `"rose"` (caution/security),
  `"inkSoft"` (faint).
- **`kind`** in `activityLog`: `"tidy"`, `"learn"`, `"skip"`, `"alert"`.
- **`kind`** in `recentActions`: `"done"`, `"skip"`, `"learn"`.
- **`severity`** in `flaggedItems`: use the `tone` set above (`"rose"` = high,
  `"wheat"` = medium).
- **`charm`**: `"observe"` → slate, `"suggest"` → wheat, `"approve"` → pasture,
  `"automate"` → brass.

### 5.3 User-action functions

Each QML function calls the Backend method of the same idea, which does the
work and updates the lists (option (a) of the original plan). Phase 5 added
`notThere(i)`, `runSearch(q)`, `importRulesFrom(url)`, `approveImport()`,
`cancelImport()`, `writeHandoff()`, `allowAutomation(id)` and
`stopAutomation(id)`; Phase 8 wired `dismissFlag(i)` and added `setAsideFlag(i)`.

| QML function | User action | Backend equivalent |
|---|---|---|
| `confirmPattern(i)` | "That's right" on a learned pattern | confirm/mark-confidence a pattern |
| `forgetPattern(i)` / `forgetAllPatterns()` | "Forget" a pattern / "Forget everything" | delete learned pattern(s) |
| `tidyItem(i)` | "Tidy" a file group | *Phase 4:* `Backend::tidyGroup` moves the group on the file worker thread (`FileOrganizer`, SECURITY.md §4) |
| `resolveDup(i)` | "Keep both" on a duplicate | resolve/ignore a duplicate |
| `dismissFlag(i)` | "Leave it" on a security flag | dismiss a security item |
| `undoAction(i)` | "Undo/Redo" an activity entry | undo a completed action |

### 5.4 Recommended new signals (`tidyRequested`, `duplicateResolved` and `flagDismissed` are declared; the rest are not)

So the backend can observe user choices in the app, add and connect signals such as:
`patternConfirmed(int i)`, `patternForgotten(int i)`, `tidyRequested(int i)`,
`duplicateResolved(int i)`, `flagDismissed(int i)`, `actionUndone(int i)`,
`charmChanged(string level)`, `navChanged(int index)`. Emit them from the
matching QML functions and connect them in `main.cpp` like §2.

---

## 6. Pop-out panels

### 6.1 `Settings.qml` ("The Notebook")

- `signal wantsClose()` — emitted by the dog-ear close; `Sheep.qml` listens and
  hides the panel.
- Demo data to replace: `watchedFolders` (`{path, note}`), `permissions`
  (`{name, glyph, line, example, current}` — the four charm levels), `learned`
  (`{pattern, destination, confidence}`).
- `TextInput` id `nameInput` (default `"Shepard"`) — the sheep's name; backend
  should read/persist `nameInput.text`.
- The **permission** radio (Observe/Suggest/Approve/Automate) reports the choice
  with `charmPicked(level)`; `Sheep.qml` passes it to `Backend.setCharm`, and both
  windows show `Backend.charm` (unified since Phase 1).

### 6.2 `ActivityHistory.qml` ("The Ledger")

- `signal wantsClose()` — same as above.
- Demo data: `history` (`{day, items:[{time,text,undone}]}`), `filterIndex`
  (`0 Today / 1 This week / 2 Everything / 3 Undone`), `rows` (built by
  `buildRows()`).
- `Undo` calls `Backend.undoAction` and is enabled only for completed moves (`canUndo`).

---

## 7. Recommended backend shape

1. **Models over arrays.** *Done in Phase 3* as `QVariantList` properties on `Backend`, built by `src/core/ViewModels`; settings are in `src/core/UiSettings`, and `Sheep.qml` passes the backend to the windows as `store`. Expose `learnedPatterns`, `toTidy`, `duplicates`,
   `flaggedItems`, `activityLog`, `statusRows`, etc. as `QAbstractListModel`
   subclasses (or `QVariantList` `Q_PROPERTY`s) on `Backend`, and bind them in
   QML instead of the local `property var` arrays. A single `QVariantMap` per row
   with the exact keys in §5.1 also works and is the lowest-effort start.
2. **`Q_INVOKABLE` actions.** Mirror §5.3 as `Backend::tidyItem(int)`,
   `resolveDuplicate(int)`, `dismissFlag(int)`, `confirmPattern(int)`,
   `forgetPattern(int)`, `undoAction(int)`, `setCharm(QString)`. The QML buttons
   call these; the backend does real work, then updates its models.
3. **Push results to the pet.** When real work finishes, emit
   `Backend::taskFinished(summary)` (already forwarded to `Sheep.taskCompleted`).
   For one-off messages, call `Sheep.say(text, kind)`.
4. **Observe user choices.** Connect the §5.4 signals (once added) to backend
   slots, so the backend learns from corrections (the feedback loop in
   `ARCHITECTURE.md` §4).
5. **Own the permission/charm.** *Done in Phase 1.* `Backend` has
   `Q_PROPERTY(QString charm ... NOTIFY charmChanged)`, `charmLevels`, and
   `Q_INVOKABLE bool setCharm(QString)`.
   - **Rules:** the levels and their rules live only in
     `src/security/PermissionPolicy`. The default is `"observe"`, and a
     missing, invalid or unreadable stored level also gives `"observe"`.
   - **Storage:** the level is saved in the `settings` table under
     `permission_level`.
   - **QML:** `Sheep.qml` is the only file that talks to `Backend`. It exposes
     `window.charm` and `window.setCharm()`. The pet's collar, Shepard and
     Settings read the level from it, and the slider and "Choose" buttons
     report the user's choice through `charmPicked(level)`.

### Minimal first wiring (smallest useful backend)

- `Backend` as a context property (already done).
- `Q_INVOKABLE Backend::notifyTaskCompleted(QString)` (already done) — drives the
  celebrate reaction.
- `Q_PROPERTY`/`Q_INVOKABLE` for `charm` and `setCharm`.
- Replace `Shepard.learnedPatterns` + `flaggedItems` + `activityLog` with backend
  models; wire `confirmPattern`/`forgetPattern`/`dismissFlag`/`undoAction`.

---

## 8. Build, resources, dependencies

- Build: `cmake --preset windows && cmake --build --preset windows`, then
  `ctest --preset windows`. It needs Qt 6.8 for MinGW 64-bit with Qt's bundled
  MinGW, CMake and Ninja (paths in `CMakePresets.json`), and builds into
  `build/cmake`. QML is bundled with `qt_add_resources` (`PREFIX "/"`,
  `BASE "src/ui"`).
- C++ modules are in the static library `eSheepCore` (`src/core`, `filesystem`,
  `intelligence`, `memory`, `security`, `system`), which links `Qt6::Core` and
  `Qt6::Sql`. Tests use `Qt6::Test` (`tests/`).
- Local storage: `src/memory/Database` opens `esheep.sqlite` in the user's
  app-data folder through Qt's `QSQLITE` driver. Schema version 2 has
  `settings`, `preferences`, `behaviour_events`, `file_patterns`,
  `action_history` and `permissions`, created by numbered migration steps.
- QML entry: `qrc:/Sheep.qml`. Components: `qrc:/components/*` (registered via
  `src/ui/components/qmldir`; `Theme` is a singleton). Panels/app:
  `qrc:/Settings.qml`, `qrc:/ActivityHistory.qml`, `qrc:/Shepard.qml`.
- **No new Qt modules or third-party dependencies are required** for the
  integration. Everything is `QtQuick` (+ `QtQuick.Shapes` already used for the
  hand-drawn bubbles/glyphs). Do not add `QtQuick.Controls`, Models, or
  GraphicalEffects unless justified — keep the dependency surface minimal.
- Windows specifics: the pet window is frameless, transparent, always-on-top
  (`Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool |
  Qt.NoDropShadowWindowHint`, `color: "transparent"`). The Shepard app is a
  frameless transparent `Qt.Window` with a custom paper chrome.

---

## 9. Verification

The frontend can be exercised without compiling the C++ host:

```
python tools/run_preview.py            # the live pet
python tools/run_preview.py --selftest # load, print QML warnings, exit after 3 s
```

And statically:

```
qmllint src/ui/**/*.qml                # 0 messages expected
```

When integrating, re-run both after each change — they catch the two classes of
error that bit us during development: static issues (`qmllint`) and runtime
issues that static analysis misses (e.g. `anchors` inside `Row`, built-in
property name clashes such as `flags` on a `Window`).

---

## 10. Frontend behaviours the backend can rely on (Prompt 6 polish)

- **Resident sheep on every page.** Home has a large cameo; every other Shepard page
  has a small header sheep (headSheep) that reacts on page change (alert on
  Security when laggedItems is non-empty, sniff on Files, yawn on System, and so
  on). Both are paused whenever the Shepard window is hidden, so they cost nothing
  while closed.
- **Page transition.** pageFade fades the page area in over 220 ms on every
  currentIndex change and when the window is shown.
- **Resizable window.** The frameless Shepard window has a stitched grip in the
  footer corner that calls startSystemResize(); minimum size is 960 x 640.
- **Pet greetings.** Sheep.qml says one short line ~2.6 s after launch
  (greetTimer) and one when Shepard opens. Both go through say(), so they obey
  the queue and the 22 s chatter floor for info bubbles.
- **Pixel crispness.** The sheep art is built on 4 px cells. Use scales of 0.5,
  0.75 or 1.0 (the pet uses uiScale: 0.75); other scales blur the pixel grid.

## 11. Visual testing tool

`python tools/snapshot.py [output_dir]` renders the pet and all seven Shepard
pages to PNG with `QQuickWindow.grabWindow()` (default `tools/snapshots/`,
git-ignored). It works for transparent windows, unlike a screen capture, and
prints any QML warnings. Run it after UI changes and look at the images.

When counting `qmllint` output from PowerShell, convert every line with
`ForEach-Object { $_.ToString() }` before filtering. A single-line warning
arrives as an error record, not a string, and is silently dropped by an
`-is [string]` filter.

## 12. Movement and dragging

- **Dragging** tracks the cursor in screen coordinates (`mapToGlobal`). Scene
  coordinates move with the window, which made the old drag feel sticky. The
  drag threshold is 3 px and starts from the press point. Lean follows drag
  velocity, and on release the sheep carries on a little with the throw
  (`finishDrop`, capped at 260 px) and eases to a stop.
- **Home.** Wherever the user last put the sheep down becomes `homeX/homeY`,
  and it will sometimes wander back there.
- **Walking** moves x and y together (`startMove`), so trips can go in any
  direction. `pickDestination` chooses between ambles, trips home, edges,
  corners, sprints across the screen (diagonals) and far spots. It favours the
  lower half of the screen and is a little lazy.
- **Energy** (0 to 1) drains on long trips and returns with rest and sleep. Low
  energy means it sits down instead of setting off, and sprints need energy
  above 0.45.
- **Arrival** depends on where it went (corner: sit, edge: look around, home:
  yawn, sprint: catch its breath). All speech goes through `say()`, so the
  usual limits apply.
- Check it with `python tools/motion_check.py`. It runs against the real QML:
  destination bounds and mix, a diagonal move sampled over time, and a simulated
  drag where the cursor moves in screen coordinates while the window moves under
  it (the window must follow 1:1).

## 13. Dancing to music

The sheep can dance to whatever the computer is playing: Spotify, YouTube,
videos, games. It is **off by default** and turned on in Shepard, Settings,
Dancing.

### How it fits together

```
system audio ──► eSheepAudio.exe ──(JSON lines on stdout)──► MusicBridge (C++) ──► Sheep.musicMessage(line)
                 WASAPI loopback                              src/MusicBridge.*        src/ui/Sheep.qml
                 + BeatAnalyzer
```

- `eSheepAudio.exe` (`src/audio/`) is a small separate program with no Qt
  dependency. It captures the default playback device with WASAPI loopback
  (the mix going to the speakers, never the microphone) and analyses it with
  `BeatAnalyzer`. It keeps nothing: no recording, no files.
- `MusicBridge` starts the helper only while dancing is on. It passes each line
  to `musicMessage()` and restarts the helper up to five times if it dies.
  The helper exits on its own when its stdin closes, so it cannot outlive the
  app.
- The pet emits `musicListeningChanged(bool)` when the user flips the setting.
  `main.cpp` connects it to `MusicBridge::setListening`.

### Message format (one JSON object per line)

| `t` | Fields | Meaning |
|---|---|---|
| `hello` | `sr`, `mode` | Helper started (`mode` is `loopback` or `wav`) |
| `beat` | `ts`, `s` | A beat at `ts` seconds; `s` is strength 0..1 |
| `feat` | `ts`, `active`, `bpm`, `energy`, `bass`, `bright`, `onset`, `pulse` | Sent every 250 ms. `bpm` is 0 until a steady pulse is found. `pulse` is 0..1 confidence in it |
| `error` | `msg` | Device missing or changed; the helper keeps retrying |

### How a dance is chosen (`Sheep.styleFor`)

This is a rough guess from the sound, not genre detection:

| Sound | Dance |
|---|---|
| Soft and dull, or quiet | `sway`: slow side-to-side lean |
| Loud and bright (distorted guitars) | `headbang` |
| Heavy bass (club, hip-hop) | `bounce` |
| Mid-tempo groove (88 to 125 BPM) | `footwork`: quick little steps |
| Anything else | `bounce` |

- It starts after 1.5 s of music with a found tempo, so steady noise such as
  rain or a fan never sets it off.
- A different style must persist for 2.5 s before the dance switches.
- It stops 3 s after the music goes quiet.
- It does not start while dragged, while the menu or a panel is open, or for
  two minutes after "Take a nap".
- Beats from the helper drive the moves. A fallback metronome covers up to
  eight missed beats.
- To swap these rules for real genre detection, use the track's title and
  artist (Windows media session) and replace `styleFor`. Nothing else changes.

### Building and testing

- The CMake build produces `eSheepAudio.exe` and `eSheepAudioTests.exe` next to
  the app on Windows.
- Without Qt: `powershell -File tools/build_audio.ps1 -Test` builds both with
  MSYS2 g++ and runs the analyzer unit tests.
- `python tools/make_test_music.py` writes four synthetic test tracks to
  `build/music/`. They are home-made stand-ins with no copyrighted music.
- `build/audio/eSheepAudio.exe --wav build/music/rock.wav` analyses a file.
- `python tools/dance_check.py` checks the dance behaviour in the real QML.
- `python tools/live_music_check.py` checks the whole chain with real sound.
  It plays a track through your speakers.
- `python tools/run_preview.py --music` runs the pet with dancing on.
- `python tools/pose_trace.py` prints the animated pose values (hop, head tilt,
  lean) after a beat for each dance. Use it rather than screenshots: a window
  grab is too slow to catch a 200 ms move and gives misleading pictures.