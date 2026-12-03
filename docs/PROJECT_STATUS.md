# eSheep — Project Status Overview

_As of Phase 9 (UI and learning upgrades). Describes the code as it
exists, not the intended final product. Phase specs are in `.kiro/specs/`;
measured results per phase are in `docs/KIRO_WRITEUP.md`._

## Current position

eSheep is a working Windows desktop pet with a C++ backend. The sheep lives on
the desktop (QML), and the Shepard, Notebook and Ledger windows show real data
from a local SQLite database. It can scan folders you choose, learn where a
type of file goes when you put a loose file somewhere through the Files page
(or from imported JSON rules), suggest matching files with a score, move them
with your approval (or on its own, if you allow it), undo moves, learn from
your answers, check storage and startup programs, warn about suspicious-looking
files, and dance to music.

## What works

| Area | What it does | Code |
|---|---|---|
| Desktop pet | Transparent always-on-top sheep, procedural pixel art, wandering, sleeping, dragging, speech bubbles, petal menu | `src/ui/Sheep.qml`, `components/` |
| Windows | Shepard (7 pages), Notebook (settings, folders, permissions, learned patterns), Ledger (history with undo) | `src/ui/*.qml` |
| Permission levels | Observe, Suggest, Approve, Automate; rules in one place; unknown actions denied | `security/PermissionPolicy` |
| Local memory | SQLite schema v3 with migrations; settings, preferences, events, patterns, action history, permissions, gap log; keyword search | `memory/Database` |
| Files | Scan watched folders on a worker thread; duplicates (only if file reading is allowed); safe moves; undo | `filesystem/*`, `core/FileWorker` |
| Learning from your moves | "Put it in…" on a loose file moves it through `FileOrganizer`, then records the pattern with that move as its first accept (score 0.67, "ask"); respects the "learn from moves" setting | `intelligence/PatternLearner`, `Backend::moveLooseFile` |
| Learning | Score (accepts+1)/(total+2); observe below 0.6, ask from 0.6, act at 0.9 with 10+ answers and permission; "Not there" and undo count as corrections | `intelligence/PreferenceEngine`, `DecisionEngine` |
| Rule import | JSON rules checked against a closed key set, practised in an empty temporary folder, learned only after Approve | `intelligence/RuleImport` |
| Kiro handoff | Markdown summary of what was learned and where it got stuck; no file contents or secrets; read-only plain-text preview and "Open file" on the Intelligence page | `core/Handoff`, `components/HandoffView.qml` |
| Editing rules | "Edit" on a pattern (Intelligence, Notebook, map): new type and destination, checked like "Put it in…"; counts kept; any automation grant revoked | `Database::updatePatternRule`, `Backend::setPatternRule` |
| Learning map | Folders, types, gaps and corrections drawn from the database (at most 60 nodes, 120 edges), with pan, zoom, hover, filters and details with Edit and Forget | `intelligence/LearningGraph`, `components/LearningMap.qml` |
| Expandable details | Ready to tidy, loose files past the eighth, the gap log grouped by kind, patterns, startup programs, flagged files, Activity and Ledger entries | `components/ExpandableCard.qml` |
| System monitor | Free space on the watched drives (or the system drive), what fills the watched folders by kind, files of 100 MB or more, programs that start with Windows (read only), a health score | `system/SystemMonitor` |
| Security monitor | Warnings for programs disguised as documents (`invoice.pdf.exe`), backwards-text names, programs in Downloads, and programs Windows marks as downloaded; "Leave it" is remembered, "Set aside" moves to the review folder and can be undone | `security/SecurityMonitor` |
| Home and Activity | What I've noticed, suggestions, computer status and a last-24-hours summary, from the data above | `Backend::updateHome`, `views::activitySummary` |
| Background checks | A fresh scan every 10 minutes while the app runs | `core/BackgroundService` |
| Music dancing | WASAPI loopback beat detection in a helper process; the sheep dances | `src/audio`, `MusicBridge` |
| Packaging | Portable Windows folder and zip | `tools/package_windows.ps1`, `tools/check_package.ps1` |

## Not built

| Area | State |
|---|---|
| Learning from moves made outside eSheep (Explorer) | Not watched. Patterns come from "Put it in…" and rule imports |
| Drag and drop | Deferred; files and rules are moved with buttons and folder pickers |
| Real malware detection | Not attempted; the security checks are name and download-mark warnings, not antivirus |
| Changing startup programs | Not offered; the list is read only |
| Installer, code signing, auto-start | Not done; the package is a folder you unzip |

## Testing

- 16 ctest suites pass in `build/cmake` (see `docs/KIRO_WRITEUP.md`).
- QML: `qmllint` 0 issues on 20 files; `models_check`, `graph_check`,
  `charm_check`, `motion_check`, `dance_check` and the preview self-test pass
  with a stand-in backend (PySide6).
- The packaged app has been checked for missing DLLs and for the SQLite driver
  loading from the package, but its GUI has not been opened on a machine
  without Qt.

## Known limitations

- Windows only; moves stay within one drive.
- The health score is a simple sum of the rules in `SystemMonitor`; it is a
  rough guide, not a measurement.
- Builds use Qt 6.8.3 MinGW; other Qt folders need `ESHEEP_QT` changed in
  `CMakePresets.json` or `-QtDir` passed to the scripts.
- The `assets/` folders are empty and unused.
