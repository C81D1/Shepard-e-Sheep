# Phase 4: Files — Tasks

No git commands. Build only in `build/cmake`.

- [x] 1. `FileScanner`: permitted roots, link/hidden/review skipping, root validation. _R1_
- [x] 2. `DuplicateDetector`: size groups, streamed SHA-256, errors. _R2_
- [x] 3. `FileOrganizer`: SECURITY.md §4 checks, free names, history, review folder, undo. _R3, R4_
- [x] 4. `FileWorker` on a `QThread`; `Backend` properties and actions; canUndo. _R5, R6_
- [x] 5. QML: Tidy, Set aside, Keep both, Undo, scanning state, folder picker. _R6_
- [x] 6. Tests: `tst_filescanner`, `tst_duplicatedetector`, `tst_fileorganizer`;
      update `tst_viewmodels`, `tst_backend`, `models_check.py`. _R7_
- [x] 7. Clean build; all tests; qmllint; QML checks. _R7.2_
- [x] 8. Add up to 8 factual lines to `docs/KIRO_WRITEUP.md`.
