# Phase 8: System and security monitors — Requirements

Fill the empty placeholders that block visible features. No git. Build only
in `build/cmake`. Delete nothing.

## R1 SystemMonitor (`src/system`)
- Free and used space on the drives holding the watched folders (the system
  drive when there are none); the fullest drive is reported.
- What fills the watched folders, by kind (Pictures, Documents, Music,
  Videos, Archives, Programs, Other), and files of 100 MB or more.
- Programs in the HKCU and HKLM `...\CurrentVersion\Run` keys, read only.
- Health score 100, minus 35 below 10% free or 15 below 20% free, minus 10
  for more than 8 startup programs, minus 5 per security warning (at most 20).
- Fills `healthScore`, `storage`, `storageBreakdown`, `healthNotes`,
  `statusRows` and the new `startupApps`.

## R2 SecurityMonitor (`src/security`)
- Warnings, not verdicts, from names, folders and Windows' Zone.Identifier
  mark only; no file contents are read and nothing is changed:
  a program named like a document or picture (`invoice.pdf.exe`), a name
  with the right-to-left character, a program or script in a Downloads
  folder, or one Windows marked as downloaded (zone 3 or 4).
- "Leave it" hides a warning and remembers it (preference category
  `dismissed_flag`). "Set aside" moves the file to the review folder through
  `FileOrganizer` at the current level; it can be undone.

## R3 Home and Activity
- `noticed` and `suggestions` come from the flags, low space, Ready to tidy,
  loose files, duplicates and the level; `activitySummary` counts the last
  24 hours of actions. The fixed "About 2 hours" text goes.

## R4 Placeholders
- `PatternLearner` takes the Phase 7 learning step out of `FileWorker`.
- `BackgroundService` asks for a rescan every 10 minutes.
- `core/Application` and `src/sheep/*` stay empty: their jobs are done by
  `main.cpp` and the QML. They are not deleted.

## R5 Verification
- `tst_monitors`, more `tst_backend` cases, `models_check`; all tests, QML
  checks, package and package checks; docs updated.
