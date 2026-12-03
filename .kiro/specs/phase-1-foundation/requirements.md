# Phase 1: Foundation — Requirements

## Introduction

Phase 1 gives the C++ side of eSheep Shepard a working base without adding any
features from later phases. It does three things:

1. Brings the empty module files under `src/core`, `src/filesystem`,
   `src/intelligence`, `src/memory`, `src/security` and `src/system` into the
   CMake build.
2. Adds SQLite storage through Qt's own SQL module.
3. Defines the permission levels (shown in the UI as the collar "charm") in one
   C++ place, as `docs/UI_INTEGRATION.md` §7 item 5 (line 283) asks.

"Phase 1" here is the project's own numbering. It differs from the roadmap in
`docs/DEVELOPMENT.md` §4, which this phase notes but does not rewrite.

Sources read: `docs/ARCHITECTURE.md`, `docs/SECURITY.md` §3–4,
`docs/UI_INTEGRATION.md` §5.2, §6.1, §7, §8, and the root `CMakeLists.txt`.
Decisions are recorded in `design.md` §1.

## Out of scope

- File scanning, organising, duplicate detection, pattern learning, security
  monitoring and system monitoring. The module files stay empty or hold only
  what Phase 1 needs.
- `src/sheep/`. Its files stay out of the build.
- The database tables listed in `ARCHITECTURE.md` §5 other than settings.
  Phase 2 adds them.
- Any change to how the UI looks. The only UI change is that three QML files
  read the level from the backend (Requirement 4).
- The §5.4 signals, list models and other backend wiring in
  `UI_INTEGRATION.md` §7, apart from `charm`.

## Requirements

### Requirement 1: Module files are part of the build

**User story:** As a developer, I want every module file compiled, so that later
phases add code to files that already build.

#### Acceptance criteria

1. WHEN CMake configures the project THEN all 22 `.cpp` and `.h` files under
   `src/core`, `src/filesystem`, `src/intelligence`, `src/memory`,
   `src/security` and `src/system` SHALL be listed in a CMake target.
2. The module files SHALL be built into one static library, `eSheepCore`, which
   both the app and the tests link.
3. WHEN a module file is still empty THEN it SHALL compile without errors.
4. The existing audio targets (`eSheepBeat`, `eSheepAudio`,
   `eSheepAudioTests`) SHALL keep building and passing unchanged.

### Requirement 2: SQLite storage

**User story:** As a developer, I want a small database class, so that later
phases can store preferences and history locally.

#### Acceptance criteria

1. The project SHALL use `Qt6::Sql` and Qt's built-in `QSQLITE` driver. It SHALL
   NOT add a separate SQLite library.
2. `Database` (`src/memory/Database.*`) SHALL open a database at a path it is
   given, and SHALL report failure without crashing if it cannot.
3. WHEN no path is given THEN the app SHALL use a file in the user's app-data
   folder (`QStandardPaths::AppDataLocation`), never the install folder.
4. On first open, `Database` SHALL create exactly two tables, `schema_version`
   and `settings`, and no others.
5. All queries SHALL use bound parameters, never string concatenation.
6. Tests SHALL use a temporary database, never the user's real one.

### Requirement 3: Permission policy in one place

**User story:** As a user, I want one clear rule for what the sheep may do at
each charm level, so the app never acts beyond what I allowed.

#### Acceptance criteria

1. The four levels SHALL be defined once, in `src/security/PermissionPolicy.*`:
   `observe` < `suggest` < `approve` < `automate`, matching `SECURITY.md` §3.
2. The policy SHALL cover exactly these actions: `ObserveFiles`,
   `ShowSuggestion`, `MoveFile`, `DeleteFile`, `RunProgram`,
   `ChangeSystemSetting`.
3. For a level and an action, the policy SHALL return **Deny**, **Ask**
   (allowed only with the user's approval each time), or **Allow** (no prompt),
   exactly as in the table in `design.md` §4.
4. `RunProgram` and `ChangeSystemSetting` SHALL be denied at every level.
5. `DeleteFile` SHALL never be allowed without approval. It SHALL be denied at
   `observe` and `suggest`, and require approval at `approve` and `automate`.
6. `suggest` SHALL deny `MoveFile`.
7. The policy's "authorised before" input SHALL be a boolean that defaults to
   `false`. It SHALL only change the result for `MoveFile` at `automate`.
8. WHEN the policy is given an action outside the six above THEN it SHALL return
   **Deny**.
9. The default level SHALL be `observe`. WHEN the stored level is missing,
   invalid or unreadable (unknown string, wrong case, empty, database not open,
   or query failed) THEN the level SHALL be `observe`.
10. Converting a level to and from its string SHALL use the exact UI strings
    `"observe"`, `"suggest"`, `"approve"`, `"automate"`.
11. No other C++ file SHALL contain its own list of levels or its own permission
    rules.

### Requirement 4: The UI reads the level from the backend

**User story:** As a user, I want the pet's collar and the Shepard app to show
the same level, so the indicator is trustworthy.

#### Acceptance criteria

1. `Backend` SHALL expose `charm` as a `Q_PROPERTY` and `setCharm(QString)` as a
   `Q_INVOKABLE`, as `UI_INTEGRATION.md` §7 item 5 describes.
2. `setCharm` SHALL accept only the four level strings, and SHALL ignore
   anything else.
3. `Sheep.qml`, `Shepard.qml` and `Settings.qml` SHALL read the level from
   `Backend.charm`, and SHALL change it only through `Backend.setCharm`.
4. The chosen level SHALL be saved in the `settings` table and restored at the
   next launch.
5. WHEN the UI runs without the C++ host (`tools/run_preview.py`) THEN it SHALL
   still launch and default to `observe`.
6. Colours, labels, text and layout SHALL not change.

### Requirement 5: Build, tests and repository

**User story:** As a developer, I want a clean, repeatable build with tests, so
I know the foundation works.

#### Acceptance criteria

1. The build SHALL use Qt 6.8 for MinGW 64-bit with its bundled MinGW compiler,
   CMake and Ninja.
2. The CMake build folder SHALL be `build/cmake`. No step SHALL delete or
   overwrite anything else in `build/`.
3. WHEN configured into an empty folder on Windows and built THEN the app, the
   audio helper and all tests SHALL build without errors.
4. WHEN the built app starts THEN the pet SHALL appear, and `qmllint`,
   `run_preview.py --selftest`, `motion_check.py` and `dance_check.py` SHALL
   still pass.
5. A test SHALL open a temporary SQLite database, create a table, insert a row,
   read it back and check the value.
6. A test SHALL cover every row of the policy table, the denial of unknown
   actions, and the fallback to `observe` for a missing, invalid or unreadable
   level.
7. All tests SHALL run through `ctest`.
8. The project SHALL be a git repository. `.gitignore` SHALL exclude build
   outputs, test music, local databases and secrets, and SHALL NOT exclude
   `.kiro/`. The list of files to commit SHALL be shown to the user and approved
   before the first commit.
9. `docs/DEVELOPMENT.md` SHALL note that this phase numbering differs from its
   roadmap.
