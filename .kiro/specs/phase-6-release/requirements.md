# Phase 6: Release — Requirements

Scope: package what exists. No new features. No git commands. Builds go only
into `build/cmake`; nothing outside `build/cmake` and test temporary folders is
deleted.

## R1 Portable Windows build
- `tools/package_windows.ps1` builds a Release configuration in
  `build/cmake/release` (preset `windows-release`) and stages
  `build/cmake/package/eSheepShepard/` with `eSheepShepard.exe` and the
  `eSheepAudio.exe` helper side by side (MusicBridge looks next to the app).
- It runs `windeployqt` with `--qmldir src/ui` (the QML is compiled into
  resources) and `--compiler-runtime`.
- The package must contain the MinGW runtime (`libgcc_s_seh-1.dll`,
  `libstdc++-6.dll`, `libwinpthread-1.dll`), the SQLite driver
  (`sqldrivers/qsqlite.dll`), the Windows platform plugin and every QML module
  `Sheep.qml` imports. Missing files are copied from the Qt install or the
  script fails.
- `LICENSE` and `README.md` are copied in, and a zip is written next to the
  folder.

## R2 Clean-machine checks (`tools/check_package.ps1`)
- Every DLL and EXE in the package imports only DLLs that are in the package
  or are Windows system DLLs (read with MinGW `objdump -p`).
- With `PATH` cut to the Windows folders, the audio helper starts and exits,
  and a Release `tst_database` copied into a scratch copy of the package
  passes, with `QT_DEBUG_PLUGINS` showing `qsqlite.dll` loaded from the
  package, not from `C:\Qt`.
- The GUI is not launched; that remains a manual check.

## R3 Licence and README
- MIT `LICENSE`.
- README: what works today, requirements, build, test, package and run steps,
  where data is stored, and the licence.

## R4 One Kiro test hook
- `.kiro/hooks/` gets one hook that runs `tools/run_tests.ps1` (configure,
  build, `ctest --timeout 60`) when a C++ source or test file is saved.

## R5 Docs
- Fix statements that are no longer true in `PROJECT_STATUS.md`,
  `DEVELOPMENT.md`, `ARCHITECTURE.md`, `UI_DESIGN.md`, `UI_INTEGRATION.md`
  and `SECURITY.md`.
- Finish `docs/KIRO_WRITEUP.md` from recorded results only, and correct any
  wrong counts in it.

## R6 Verification
- Clean `build/cmake`, all ctest suites, qmllint, the QML checks, the package
  script and the package checks.
