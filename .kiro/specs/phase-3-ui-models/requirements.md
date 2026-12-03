# Phase 3: UI models — Requirements

Replace the demonstration arrays in `Shepard.qml`, `Settings.qml` and
`ActivityHistory.qml` with data from the backend, following
`docs/UI_INTEGRATION.md`:
- §5.1 (line 179): the data shapes.
- §5.2 (line 222): the enum strings.
- §5.3 (line 231): the user actions.

Persist the settings, and show empty states. No redesign.

## Decisions

- **Only real data.** The file scanner, duplicate detector, security monitor,
  system monitor and decision engine do not exist yet. Their lists are
  backend-owned and empty until those phases fill them: `toTidy`,
  `duplicates`, `flaggedItems`, `statusRows`, `storageBreakdown`,
  `healthNotes`, `suggestions`, `noticed` and `activitySummary`. The health
  score is unknown (`-1`). No data is invented.
- **Undo stays off.** Nothing can move files back yet, so each activity entry
  has `canUndo: false` and its Undo button is disabled. Marking a move undone
  without moving the file would be false.
- **Only `Sheep.qml` talks to `Backend`**, as in Phase 1. It passes the backend
  to the three windows as `store`.
- **Fixed text stays in QML.** Page titles, moods, "What I look for" and the
  permission descriptions are fixed text, not demonstration data.
- **Settings toggles are stored, not acted on.** This phase persists their
  values. Changing how the sheep behaves when they change is later work.

## Requirements

### R1. Backend models
1. `Backend` SHALL expose every §5.1 list used by the three windows as a
   `QVariantList` property, using the §5.1 keys and the §5.2 strings. Items
   also carry an `id` where an action needs one.
2. Learned patterns SHALL come from the `file_patterns` table. Activity, recent
   actions and the Ledger's history SHALL come from `action_history`.
3. `learningConfidence` SHALL be the mean pattern confidence, or 0 when there
   are none. `patternsThisWeek` SHALL count the patterns seen in the last 7 days.
4. The conversion from database records to these shapes SHALL be pure functions
   in `eSheepCore`, so it can be unit-tested.

### R2. Actions (§5.3)
1. "That's right" SHALL toggle a pattern's `confirmed` flag in the database.
2. "Forget" SHALL delete one pattern.
3. "Forget everything" SHALL clear the patterns, preferences and behaviour
   events.
4. After any change, the lists SHALL update without a restart.
5. Tidy, Keep both and Leave it SHALL emit the §5.4 signals
   (`tidyRequested`, `duplicateResolved`, `flagDismissed`) and change nothing.
   Their lists are empty for now.

### R3. Settings
1. Every toggle and slider in Shepard's Settings, Intelligence and Notebook
   pages, the sheep's name, and the watched folders SHALL be saved in the
   `settings` table and restored at the next launch.
2. Settings that appear in both windows SHALL share one key: chatter, quiet
   hours, sounds, and stepping aside in fullscreen.
3. The defaults SHALL be defined in one C++ place and SHALL equal the values
   the UI showed before this phase.
4. `setSetting` SHALL reject unknown keys and wrong types. Levels SHALL be 0–2,
   and the name SHALL be 1–40 characters after trimming.
5. A missing, invalid or unreadable stored value SHALL fall back to its
   default.

### R4. Empty states
Every card fed by a list SHALL show a short line when the list is empty:
- Home: computer status, what I've noticed, suggestions, recent actions.
- System: storage and health notes.
- Notebook: watched folders and what I've learned.

The unknown health score SHALL read "Not checked yet" with an empty bar. The
existing empty states (patterns, Ready to tidy, duplicates, flags, activity)
SHALL keep working.

### R5. Tests and build
1. Unit tests SHALL cover the view conversions, the settings defaults and
   validation, and saving and loading settings.
2. A QML check SHALL confirm that the windows show backend data, show empty
   states when the lists are empty, and route toggles and actions to the
   backend.
3. A clean `build/cmake` build and all tests SHALL pass, with `qmllint`
   reporting 0 messages.
