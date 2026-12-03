# Phase 1: Foundation — Tasks

No git commands in this phase. The user handles git and pushing.
Only `build/cmake` may be cleared.

- [x] 0. Repository and toolchain
  - [x] 0.1 Update `.gitignore` (design §7). Do not ignore `.kiro/`.
  - 0.2 *(Removed: no git.)*
  - 0.3 *(Removed: no git.)*
  - [x] 0.4 Installed with aqtinstall 3.3.0 (O2) to `C:\Qt`: Qt 6.8.3 `win64_mingw`,
        MinGW 13.1.0, CMake 3.30.5, Ninja 1.12.1.
  - _Requirements: 5.1, 5.8_

- [x] 1. Put the module files in the build
  - [x] 1.1 Add the `eSheepCore` static library with the 22 module files.
        Include root `src/`. Link `Qt6::Core`.
  - [x] 1.2 Link `eSheepShepard` to `eSheepCore`. Raise `find_package` to Qt 6.8.
  - [x] 1.3 Move `enable_testing()` to the top level. Add
        `add_subdirectory(tests)`.
  - [x] 1.4 Add `CMakePresets.json` (`windows`: Ninja, `build/cmake`, Qt's MinGW).
  - [x] 1.5 Configure into the empty `build/cmake` and build. Confirm
        `eSheepAudioTests` still passes, and that nothing else in `build/`
        changed. *(Needs 0.4.)*
  - _Requirements: 1.1–1.4, 5.2, 5.3_

- [x] 2. SQLite
  - [x] 2.1 Add `Sql` and `Test` to `find_package`. Link `Qt6::Sql` to
        `eSheepCore`.
  - [x] 2.2 Implement `Database` (design §5).
  - [x] 2.3 Write `tests/memory/tst_database.cpp` (design §8).
  - [x] 2.4 Build and run `ctest`. *(Needs 0.4.)*
  - _Requirements: 2.1–2.6, 5.5, 5.7_

- [x] 3. Permission policy
  - [x] 3.1 Add `src/security/PermissionPolicy.h/.cpp` to `eSheepCore`
        (design §4), including `load` and `save`.
  - [x] 3.2 Write `tests/security/tst_permissionpolicy.cpp` (design §8).
  - [x] 3.3 Build and run `ctest`. *(Needs 0.4.)*
  - _Requirements: 3.1–3.11, 5.6, 5.7_

- [x] 4. Backend owns the charm
  - [x] 4.1 Add `charm`, `charmLevels` and `setCharm` to `Backend`.
  - [x] 4.2 Open the database in `main.cpp` before loading QML.
  - [x] 4.3 Route the level through `Sheep.qml` to the pet, `Shepard.qml` and
        `Settings.qml` (design §6). Bindings only.
  - [x] 4.4 Write and run `tools/charm_check.py` (design §8).
  - [x] 4.5 `qmllint` (0 messages), `run_preview.py --selftest`, and a
        `snapshot.py` render compared with the one taken before the change.
  - _Requirements: 4.1–4.6_

- [-] 5. Verify and close
  - [x] 5.1 Clear only `build/cmake`. Configure, build and `ctest`.
        *(Needs 0.4.)*
  - [ ] 5.2 Run `windeployqt` and launch `eSheepShepard.exe`. Confirm:
    - the pet appears;
    - changing the charm in Shepard changes the pet's collar;
    - the level is kept after a restart.
    
    *(Not done: launching the GUI was out of scope for the verification run, and `windeployqt` was not run.)*
  - [x] 5.3 Re-run `motion_check.py`, `dance_check.py` and
        `build_audio.ps1 -Test`.
  - [x] 5.4 Update `docs/UI_INTEGRATION.md` §7 item 5 and §8, and add the phase
        numbering note to `docs/DEVELOPMENT.md`.
  - [x] 5.5 Add up to 8 factual lines to `docs/KIRO_WRITEUP.md`. *(No commit.)*
  - _Requirements: 5.3, 5.4, 5.9_
