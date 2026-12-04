# Kiro write-up

## How Kiro was used

- Before the phases, Kiro wrote the creative direction (`docs/UI_DESIGN.md`), built the Shepard window, the motion and music-dancing work, and the integration contract (`docs/UI_INTEGRATION.md`).
- Each backend phase started with a short spec in `.kiro/specs/phase-N-*/` (`requirements.md` and `tasks.md`; phases 1 and 2 also have `design.md`), then Kiro wrote the code and tests and ticked the tasks.
- Standing rules for every phase: no git commands, build only in `build/cmake`, run all tests with a 60-second timeout, delete nothing outside `build/cmake` and test temporary folders, and stop if a fix fails twice.
- Each phase ended with a clean `build/cmake` build, all ctest suites, `qmllint` and the PySide6 QML checks; the results below are the ones recorded at the time.
- One Kiro hook, `.kiro/hooks/run-tests-on-save.json`, runs `tools/run_tests.ps1` when a `.cpp` or `.h` file under `src/` or `tests/` is saved.

## Phase 1: Foundation

- Phase 1 adds the static library `eSheepCore` with the 22 module files in `src/core`, `filesystem`, `intelligence`, `memory`, `security` and `system`; `src/sheep` stays out of the build.
- SQLite goes through Qt's `QSQLITE` driver (`Qt6::Sql`); `esheep::Database` creates only `schema_version` and `settings`, and every query that takes a value uses bound parameters.
- The permission levels and rules live only in `src/security/PermissionPolicy`: unknown actions are denied, and a missing, invalid or unreadable level gives `observe`.
- `Backend` exposes `charm`, `charmLevels` and `setCharm`, and saves the level in `settings` as `permission_level`; `Sheep.qml` is the only QML file that talks to it.
- Qt 6.8.3 `win64_mingw`, MinGW 13.1.0, CMake 3.30.5 and Ninja 1.12.1 were installed to `C:\Qt` with aqtinstall 3.3.0.
- `tools/charm_check.py` checks the QML wiring with a stand-in `Backend`; 14 of 14 checks pass.
- Existing checks still pass: `qmllint` 0 messages on 16 files, the preview self-test, `motion_check.py` 14/14, `dance_check.py` 28/28, audio unit tests 16/16.
- A clean `cmake --preset windows` build of all 45 steps succeeded with no code changes; `ctest --timeout 60` passed 3 of 3: `audio_analyzer`, `tst_database` (9 passed, 0 skipped) and `tst_permissionpolicy` (67 passed, including all 48 policy-table rows, 0 skipped).

## Phase 2: Memory

- `Database` now has schema version 2, adding `preferences`, `behaviour_events`, `file_patterns`, `action_history` and `permissions` to `schema_version` and `settings`.
- Migrations are numbered steps, each in its own transaction; a newer database is refused and left byte-for-byte unchanged.
- A Phase 1 (version 1) database upgrades to version 2 with its settings intact, which `tst_migrations` checks.
- Moves are stored with both paths; the reverse move is offered only for a completed move, and `markUndone` succeeds once.
- Stored permissions use action names from `PermissionPolicy`, and a grant cannot make deleting files, running programs or changing system settings `Allow`.
- One bug was fixed during testing: unset text fields were bound as SQL NULL and rejected by NOT NULL columns.
- The Phase 1 test that expected exactly two tables was updated to the seven Phase 2 tables, as the Phase 2 spec requires.
- A clean `build/cmake` build passed 5 of 5 ctest suites: `tst_memory_tables` 17 passed and `tst_migrations` 6 passed, with no compiler warnings.

## Phase 3: UI models

- The demonstration arrays in `Shepard.qml`, `Settings.qml` and `ActivityHistory.qml` were replaced with `QVariantList` properties on `Backend`, using the keys in `docs/UI_INTEGRATION.md` §5.1.
- Patterns come from `file_patterns`, and Activity and the Ledger come from `action_history`; lists with no data source yet (scanner, security, system, suggestions) are empty, not invented.
- 23 settings (toggles, sliders, the sheep's name and the watched folders) are stored under `ui.` in the `settings` table; defaults and validation live in `src/core/UiSettings`.
- Undo buttons are disabled (`canUndo: false`), because no file mover exists yet to move a file back.
- A pre-existing bug was fixed: Notebook tabs did not change page when clicked, because `NotebookTabs.selected` was not handled.
- New C++ tests: `tst_uisettings` 13, `tst_viewmodels` 10 and `tst_backend` 8 passed, with `tst_backend` driving the real `Backend` against a temporary database.
- `tools/models_check.py` passed 56 checks with a stand-in backend, covering empty states, data display, actions and settings in all three windows.
- A clean `build/cmake` build passed 8 of 8 ctest suites with `qmllint` at 0, and the earlier `charm_check`, `motion_check` and `dance_check` still pass.

## Phase 4: Files

- `FileScanner`, `DuplicateDetector` (size, then streamed SHA-256) and `FileOrganizer` run on a `QThread` worker with its own database connection.
- Moves follow SECURITY.md §4: policy check, source and destination inside watched folders, no links, same drive, a free name instead of overwriting, and a `proposed` record before the rename.
- A rename that fails, for example on a locked file, leaves the file in place and records the move as `failed`; no test lost a file.
- Duplicates are set aside in `<watched folder>/eSheep Review`, and undo moves a file back only if nothing is now at its original path.
- The duplicate check hashes nothing while the "Never read file contents" setting is on, which is the default.
- Testing found that `QFileInfo::canonicalFilePath` does not resolve Windows junctions, so a path through a junction counted as inside; `isInside` now refuses any link below the watched folder.
- New tests `tst_filescanner` 12, `tst_duplicatedetector` 8 and `tst_fileorganizer` 19 passed, covering real symbolic links, junctions, shortcuts, locked files and name conflicts.
- A clean `build/cmake` build passed 11 of 11 ctest suites with no compiler warnings, and `models_check.py` covers Tidy, Set aside, Keep both and Undo.

## Phase 5: Learning

- `PreferenceEngine` scores each pattern as (accepts+1)/(total+2); a Tidy click is one accept, and "Not there" or undoing a pattern's move is one reject, logged as a `correction` event.
- `DecisionEngine` observes below 0.6, asks from 0.6 to below 0.9, and acts at 0.9 or more with 10 or more examples only if `PermissionPolicy` allows (Automate plus a per-pattern `MoveFile` grant).
- Moves made without asking go through the same `FileOrganizer` checks, store their `pattern_id`, and can be undone from Activity.
- Schema v3 adds `accepts`, `total`, `pattern_id` and a `gap_log` table; keyword search ANDs bound `LIKE` patterns over activity, patterns, preferences and gaps.
- Rule import reads JSON against a closed key set, rejects `..`, absolute paths and the review folder, practises in an empty temporary folder, and learns nothing until Approve; nothing in the file is run.
- The Kiro handoff is Markdown built from the database only: no file contents, secret-looking settings redacted, and the home folder shown as `~`.
- New suites `tst_learning` (12 tests), `tst_ruleimport` (12, one of them with 12 unsafe-path cases) and `tst_handoff` (5) passed; `tst_backend` grew to 14 and `tst_migrations` gained a v2 to v3 upgrade test.
- A clean `build/cmake` build passed 14 of 14 ctest suites with no compiler warnings; `qmllint` reported 0 issues and `models_check`, `charm_check`, `motion_check` and `dance_check` passed.

## Phase 6: Release
- `tools/package_windows.ps1` builds the new `windows-release` preset in `build/cmake/release`, runs `windeployqt --qmldir src/ui --compiler-runtime`, and makes sure the MinGW runtime DLLs and `sqldrivers/qsqlite.dll` are present; the package is 1,352 files (66 MB), and the zip is 25.4 MB.
- `tools/check_package.ps1` found that all 89 packaged binaries import only packaged or Windows DLLs, and that none needs a debug Qt DLL.
- With `PATH` cut to the Windows folders, the audio helper started and exited, and a Release `tst_database` passed with `QT_DEBUG_PLUGINS` showing `qsqlite.dll` loaded from the package, not from `C:\Qt`.
- The first clean-PATH run of `tst_database` failed with `STATUS_DLL_NOT_FOUND` because it needs `Qt6Test.dll`, which the app does not ship; the check now adds only that DLL to its scratch copy.
- Reading the test's output through .NET pipes returned nothing even though it passed, so the check now redirects output to files.
- The GUI was not opened on a machine without Qt; that check is still manual.
- Added an MIT `LICENSE`, build, test, package and run steps in the README, `tools/run_tests.ps1` and the Kiro hook, and corrected stale statements in `PROJECT_STATUS.md`, `DEVELOPMENT.md`, `ARCHITECTURE.md`, `UI_DESIGN.md`, `UI_INTEGRATION.md` and `SECURITY.md`.
- A clean `build/cmake` build passed 14 of 14 ctest suites; `qmllint` reported 0 issues on 16 files, and `models_check`, `charm_check`, `motion_check`, `dance_check` and the preview self-test passed. No source code changed in this phase.

## Phase 7: Learning from your own moves

- Until this phase, the app could only get patterns from rule imports: `PatternLearner` was empty and nothing else called `recordPattern`.
- A scan now lists up to 50 loose files (files with an extension, directly in a watched folder, of a type and folder no pattern covers), and the Files page has "Put it in…" with a folder picker.
- `Backend::moveLooseFile` refuses folders that are missing, outside the watched folders, or in the review folder; the move itself runs on the worker through `FileOrganizer::move` at the current permission level.
- After a successful move, and only while "learn from moves" is on, the worker records the pattern with canonical paths, counts the move as one accept (score 0.67, "ask") and links it with the new `Database::setActionPattern`, so undoing it is a correction.
- The new `tst_backend` test `learnsFromTheUsersOwnMove` starts with no pattern: the first move gives 2/3, the matching file appears in Ready to tidy with that score, Tidy raises it to 0.75, undo lowers it to 0.6, and undoing the first move gives 0.5, which stops the suggestion.
- `learningRespectsLimits` checks refused destinations, Observe moving and learning nothing, and the setting off moving without learning; `models_check` covers the card, the score text and the call.
- Running `tst_backend` on its own showed that the Phase 4 duplicates test was timing-dependent: files written in the same instant tie on age, and the tie goes to "a copy.jpg" by path. The test now makes the original a day older; three repeated runs then passed 18 of 18.
- A `build/cmake` build passed 14 of 14 ctest suites; `qmllint` reported 0 issues and all QML checks passed; the rebuilt package passed every `check_package.ps1` check. The GUI was not opened.

## Phase 8: System and security monitors
- `SystemMonitor` reports free space on the watched drives (or the system drive), what fills the watched folders by kind, files of 100 MB or more, and the HKCU and HKLM `Run` programs (read only), with a health score built from fixed rules.
- `SecurityMonitor` warns about programs named like documents (`invoice.pdf.exe`), names with the right-to-left character, and programs in Downloads or marked by Windows as downloaded; it reads names, folders and the Zone.Identifier stream only.
- "Leave it" is remembered as a `dismissed_flag` preference; "Set aside" moves the file to the review folder through `FileOrganizer` at the current level, and Undo brings it back.
- Home's noticed, suggestions and status rows and Activity's last-24-hours summary are now built from real data; the fixed "About 2 hours" text was removed.
- `PatternLearner` now holds the Phase 7 learning step and `BackgroundService` asks for a rescan every 10 minutes; `core/Application` and `src/sheep/*` stay empty and were not deleted.
- New suite `tst_monitors` passed 17 tests, including a real Zone.Identifier stream on NTFS; `tst_backend` passed 19, with a monitors test covering flags, dismissal across scans, set aside at Observe (refused) and Approve, and undo.
- Two bugs were caught by the tests before release: a regex edit merged two `QString::arg` calls ("Pictures (s file%3)"), and `dance_check` failed 3 times in a row because its final step allowed 4.2 s for a switch the code makes at about 4.3 s; a trace showed the margin, and the check now plays 4.0 s instead of 3.2 s. No dance code changed.
- 15 of 15 ctest suites passed; `qmllint` 0 issues; all QML checks passed (`dance_check` twice after the fix); the rebuilt package passed every `check_package.ps1` check. The GUI was not opened.

## Phase 9: UI and learning upgrades
- Handoff viewer: Intelligence shows `handoffText()` in a read-only `TextEdit` with `textFormat: PlainText`, so markup and links in it are shown, not followed; "Open file" appears once `writeHandoff()` returns a path.
- `Database::updatePatternRule` changes only the type and destination; `tst_learning` checks that accepts, total, occurrences and confirmed are kept and that a rule duplicating another is refused.
- `Backend::setPatternRule` normalises the type (trim, lower case, one leading dot, 1 to 20 letters or digits), reuses the "Put it in…" destination check, refuses the pattern's own source folder, and revokes any `MoveFile` grant, so an edited rule asks until "Let it act" is used again; `tst_backend` covers each refusal and the re-approval.
- "Edit" opens the new `PatternRuleEditor` in the Intelligence page, the Notebook and the map details.
- `ExpandableCard` (click or Space/Enter, `Accessible.name`, instant with "Calm motion") is used for Ready-to-tidy details, loose files past the eighth, the gap log grouped by kind, pattern details, startup programs and flagged-file paths; Activity and Ledger entries open in place to show the whole line.
- The Ledger's hover area covered its Undo buttons; it now stops 120 px short of them.
- `LearningGraph` builds at most 60 nodes and 120 edges with stable ids and a fixed four-column layout; `tst_learninggraph` passed 10 tests, `tst_backend` 21 and `tst_learning` 16, and the new `tools/graph_check.py` passed 31 checks, including real mouse hover, click and drag.
- Fixes during testing: a Canvas property named `focus` clashed with a final Qt property and stopped Sheep.qml loading; delegates reading `parent.width` while being destroyed logged TypeErrors; a models_check finder matched the map instead of the editor.
- 16 of 16 ctest suites passed; `qmllint` 0 issues on 20 files; all QML checks passed (`models_check` 117 checks); the Release package (1,352 files, 66.3 MB) passed `check_package.ps1`. Drag and drop was not built, and the GUI was not opened.

## Cleanup
- At the user's request, the eight empty placeholder files were deleted (`src/sheep/SheepController`, `AnimationController`, `BehaviourController`, and `src/core/Application`, `.h` and `.cpp` each), along with the empty `src/sheep` folder; all were 0 bytes, and `Application` was removed from `CMakeLists.txt`. The sheep's animation and behaviour stay in QML.

## Terminal handoff
- esheep-handoff (src/tools/handoff_cli.cpp, Qt Core and SQL only) writes kiro-handoff.json, kiro-handoff.md, GUIDE.md, GLOSSARY.md and KIRO_TASKS.md from the app's database; it never creates a missing database and never opens a user file.
- Handoff::buildJson carries the same facts as the Markdown (format version 1). The documents are text in HandoffDocs.cpp with their thresholds and versions filled from the code's own constants.
- 	st_handoffdocs checks that the guide names every JSON field and the glossary every setting, level, verdict and gap kind. .kiro/steering/esheep-handoff.md tells Kiro how to read the folder.


## Ask Kiro from the app
- `KiroRunner` starts `kiro-cli chat --v3 --no-interactive` with the prompt on stdin and no trust flags, so a headless Kiro has no tools. It finds the CLI on PATH, never installs it, and shows install steps (the PowerShell line and the download page) when it is missing. A run times out after three minutes and can be cancelled.
- `Backend::askKiro` is refused while `keep_local` is on. The prompt holds the handoff JSON, the guide and the glossary; Kiro's reply is split at `BEGIN RULES` / `END RULES`, saved as `kiro-rules.json`, and imported through the existing `RuleImport` check, practice run and approval.
- `tst_kirorunner` (15 tests, with `fake_kiro` standing in for the CLI), four new `tst_backend` tests and `tools/kiro_check.py` cover the states, the plain-text display and the refusal paths. The real Kiro CLI was not run.
