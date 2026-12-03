# Phase 1: Foundation — Design

## 1. Decisions

| # | Question | Decision |
|---|---|---|
| Q1 | Toolchain | Qt 6.8 for MinGW 64-bit, with its bundled MinGW, CMake and Ninja |
| Q2 | QML changes | `Sheep.qml`, `Shepard.qml` and `Settings.qml` read the level from `Backend.charm` and change it through `Backend.setCharm`. No visual change |
| Q3 | Phase numbering | Follow the project's numbering; add a note to `DEVELOPMENT.md` |
| Q4 | New Qt modules | Add `Qt6::Sql` and `Qt6::Test` |
| Q5 | Build folder | `build/cmake` |
| Q6 | Actions | `ObserveFiles`, `ShowSuggestion`, `MoveFile`, `DeleteFile`, `RunProgram`, `ChangeSystemSetting` |
| Q7 | Policy table | §4. `suggest` denies moves. Running programs and changing system settings are denied at every level for now. Deleting always needs approval, and is denied at `observe` and `suggest` |
| Q8 | "Authorised before" | A boolean, default `false` |
| Q9 | Tables | `schema_version` and `settings` only. Phase 2 adds the rest of `ARCHITECTURE.md` §5 |
| Q10 | `src/sheep/` | Stays out of the build |
| Q11 | Git | **No git.** No git command is run in this phase. The user handles git and pushing |
| O1 | Clean builds | Only `build/cmake` may be cleared. Nothing else in `build/` is touched |
| O2 | Installing Qt | aqtinstall, approved by the user (replaces the earlier answer). No Qt account needed |
| O3 | Root files | `.gitignore` ignores `opencode.json` and `.vscode/` as personal settings. `sheep-preview.html` is not ignored |
| O4 | Unknown actions | Out-of-range `Action` values are denied. There is no string form of actions in Phase 1 |
| — | Safety defaults | A missing, invalid or unreadable level falls back to `observe`. Unknown actions are denied. Both are tested |

### Toolchain (installed)

Installed with aqtinstall 3.3.0 into `C:\Qt`:
- Qt 6.8.3, `win64_mingw`, essential archives only.
- MinGW 13.1.0 (`Tools\mingw1310_64`).
- CMake 3.30.5 (`Tools\CMake_64`).
- Ninja 1.12.1 (`Tools\Ninja`).

These match the paths in `CMakePresets.json`.

## 2. Current state

- **Root `CMakeLists.txt`:** one Qt executable `eSheepShepard` (`main.cpp`,
  `Backend`, `MusicBridge`), with QML in a resource bundle, linking only
  `Qt6::Quick`. On Windows it also builds `eSheepBeat`, `eSheepAudio` and
  `eSheepAudioTests`, with `enable_testing()` inside the Windows block.
- **`tests/CMakeLists.txt`** is empty and not included.
- **The 22 module files are empty**, except `src/system/SystemMonitor.cpp`,
  which holds the comment `//System Moniter`.
- **`Backend`** has `notifyTaskCompleted`, the `taskFinished` signal and four
  placeholder slots. It has no `charm`.
- **The charm today:**
  - `Shepard.qml:2207` sets a property that only Shepard sees.
  - `Sheep.qml:833` hard-codes the pet's collar to `"observe"`.
  - `Settings.qml:23` is demo data with Observe marked as current.
- **No git repository.** `.gitignore` lists `build/`, `tools/snapshots/` and
  `__pycache__/`.

## 3. Build structure

```
eSheepCore (static library: Qt6::Core, Qt6::Sql)
  src/core/         Application, BackgroundService                    (empty)
  src/filesystem/   FileScanner, FileOrganizer, DuplicateDetector     (empty)
  src/intelligence/ PatternLearner, PreferenceEngine, DecisionEngine  (empty)
  src/memory/       Database                                          (Phase 1)
  src/security/     SecurityMonitor (empty), PermissionPolicy (new, Phase 1)
  src/system/       SystemMonitor                                     (empty)

eSheepShepard (app)       eSheepCore, Qt6::Quick
eSheepCoreTests (tests)   eSheepCore, Qt6::Test
eSheepBeat / eSheepAudio / eSheepAudioTests   unchanged
```

- The library takes `src/` as its include root (`#include "memory/Database.h"`).
- `find_package(Qt6 6.8 REQUIRED COMPONENTS Quick Sql Test)`.
- `enable_testing()` moves to the top level, and `add_subdirectory(tests)` is
  added. The audio test stays in the Windows block.
- `CMakePresets.json` has a `windows` preset:
  - Ninja generator, build folder `build/cmake`, Debug.
  - `CMAKE_PREFIX_PATH=C:/Qt/6.8.x/mingw_64`.
  - The compiler is Qt's bundled MinGW, `C:/Qt/Tools/mingw1310_64/bin/g++.exe`.

  The exact version folder is filled in after installing.
- The audio helper is built by the same MinGW toolchain. `tools/build_audio.ps1`
  stays as it is, with its MSYS2 compiler, writing to `build/audio`.

## 4. Permission policy

### Rules

`Deny`, `Ask` (needs approval each time), `Allow` (no prompt):

| Action | observe | suggest | approve | automate |
|---|---|---|---|---|
| ObserveFiles | Allow | Allow | Allow | Allow |
| ShowSuggestion | Deny | Allow | Allow | Allow |
| MoveFile | Deny | Deny | Ask | Allow if authorised before, else Ask |
| DeleteFile | Deny | Deny | Ask | Ask |
| RunProgram | Deny | Deny | Deny | Deny |
| ChangeSystemSetting | Deny | Deny | Deny | Deny |
| any other value | Deny | Deny | Deny | Deny |

### Interface

`src/security/PermissionPolicy.h`:

```cpp
namespace esheep {

class Database;

enum class PermissionLevel { Observe, Suggest, Approve, Automate };
enum class Action { ObserveFiles, ShowSuggestion, MoveFile, DeleteFile,
                    RunProgram, ChangeSystemSetting };
enum class Decision { Deny, Ask, Allow };

class PermissionPolicy {
public:
    static constexpr PermissionLevel defaultLevel = PermissionLevel::Observe;
    static constexpr const char *settingKey = "permission_level";

    // The only place the rules live (table above).
    static Decision decide(PermissionLevel level, Action action,
                           bool authorisedBefore = false);

    static QString toString(PermissionLevel level);           // "observe" ...
    static PermissionLevel fromString(const QString &text, bool *ok = nullptr);
    static QStringList levelNames();                          // in order

    // Missing, invalid or unreadable -> Observe. db may be null or closed.
    static PermissionLevel load(const Database *db);
    static bool save(Database *db, PermissionLevel level);
};

} // namespace esheep
```

- **Covering every action:** `decide` switches on `action` with a case for each
  of the six and no `default`. The compiler then warns if a seventh action is
  added without a rule. After the switch, the function returns `Deny`, which
  catches out-of-range values (O4).
- **The fixed rules:** `RunProgram` and `ChangeSystemSetting` return `Deny`
  before the level is looked at. `DeleteFile` can never return `Allow`.
- **`fromString`:**
  - It is exact and case-sensitive.
  - Anything else (unknown, empty, `"Observe"`) returns `Observe` with
    `*ok = false`.
- **`load`** returns `Observe` if `db` is null, the database is not open, the
  key is missing, the query fails, or the stored text is not a valid level.
- **Pure logic:** apart from `load` and `save`, these are pure functions with
  no state.

## 5. Database

`src/memory/Database.h`:

```cpp
namespace esheep {

class Database {
public:
    explicit Database(const QString &connectionName = QStringLiteral("esheep"));
    ~Database();                         // closes and removes the connection

    bool open(const QString &path = {}); // empty = default app-data file
    bool isOpen() const;
    QString lastError() const;
    QSqlDatabase handle() const;

    // Returns false in *ok on a missing key or a failed query.
    QString setting(const QString &key, bool *ok = nullptr) const;
    bool setSetting(const QString &key, const QString &value);
};

} // namespace esheep
```

- **Connections:** `QSqlDatabase::addDatabase("QSQLITE", connectionName)`, so
  tests can open isolated connections.
- **Default path:** `QStandardPaths::writableLocation(AppDataLocation) +
  "/esheep.sqlite"`. The folder is created if missing.
- **First open** runs in one transaction and creates:
  - `schema_version(version INTEGER NOT NULL)` with one row, `1`.
  - `settings(key TEXT PRIMARY KEY, value TEXT NOT NULL)`.

  No other tables are created.
- **Queries:** every one uses `prepare` and `bindValue`.
- **Threading:** Phase 1 uses the GUI thread. Queries are tiny.

## 6. Backend and UI wiring

- **`Backend` gains:**
  - `Q_PROPERTY(QString charm READ charm NOTIFY charmChanged)`
  - `Q_PROPERTY(QStringList charmLevels READ charmLevels CONSTANT)`
  - `Q_INVOKABLE bool setCharm(const QString &level)`: rejects anything
    `fromString` does not accept, saves through `PermissionPolicy::save`, and
    emits `charmChanged`.
- **Startup in `main.cpp`:**
  - Opens the database before loading QML, and gives it to `Backend`, which
    sets the level with `PermissionPolicy::load`.
  - If the database cannot open, the app still starts at `observe`, logs a
    warning, and `setCharm` still works for that session.
- **QML, bindings only, no visual change.** Only `Sheep.qml`, the root that
  owns the other two windows, touches `Backend`:
  - `Sheep.qml` has `readonly property string charm`, bound to `Backend.charm`
    when the C++ host is present, and to a local value otherwise (the PySide6
    preview has no `Backend`).
  - `Sheep.qml` has `function setCharm(level)`, which calls `Backend.setCharm`
    when the host is present, or sets the local value otherwise.
  - The pet's collar binds to `window.charm`.
  - `Shepard` and `Settings` receive `charm: window.charm`, and report the
    user's choice with a new `charmPicked(string level)` signal that
    `Sheep.qml` sends to `setCharm`.
  - Shepard's Appearance slider takes `currentIndex` from the level, and its
    `onSelected` emits `charmPicked`.
  - In `Settings.qml`, "you're here" and "Chosen" come from the level, and
    "Choose" emits `charmPicked`. The hard-coded `current` fields are removed,
    so the level has one source.
  - Keeping `Backend` in one file means one `qmllint disable` block instead of
    three, and the two reusable windows do not depend on a global.
- **Presentation stays in QML:** colour and label helpers (`charmColor`,
  `charmLabel`, `SheepArt.charmColor`) are presentation, not policy.

## 7. Repository

No git command is run in this phase. Only `.gitignore` is updated, so it is
ready when the user sets up git:

```
# build outputs (includes build/audio, build/cmake and build/music test tracks)
build/
tools/snapshots/
__pycache__/
*.pyc

# local databases
*.sqlite
*.sqlite3
*.db
*-journal
*-wal
*-shm

# secrets
.env
.env.*
*.pem
*.key
*.pfx
*.p12
secrets/

# personal tool settings
.vscode/
opencode.json
```

`.kiro/` is not ignored.

## 8. Tests (Qt Test)

- **`tests/memory/tst_database.cpp`**, all in a `QTemporaryDir`:
  - Open a database, then create a table, insert a row, select it and compare
    the value.
  - `schema_version` is 1, and exactly two tables exist.
  - A setting written and read back matches. Reading a missing key gives
    `ok == false`.
  - Opening a path that cannot be created fails cleanly, with a non-empty
    `lastError`.
- **`tests/security/tst_permissionpolicy.cpp`:**
  - A data-driven test of all 24 level and action cells, with
    `authorisedBefore` both `false` and `true`.
  - The default for `authorisedBefore` is `false`: `decide(Automate, MoveFile)`
    returns `Ask`.
  - `DeleteFile` never returns `Allow`. `RunProgram` and `ChangeSystemSetting`
    always return `Deny`.
  - Unknown actions: `static_cast<Action>(99)` and `static_cast<Action>(-1)`
    return `Deny` at every level.
  - Level fallback:
    - `fromString` with `""`, `"Observe"`, `"admin"` or `"automate "` returns
      `Observe` with `ok == false`.
    - `load(nullptr)` returns `Observe`, and so does `load` on a closed
      database.
    - `load` returns `Observe` when the key is missing, and when it is stored
      as `"root"`.
    - `save` followed by `load` gives the saved level back for all four levels.
  - The string round trip works for all four levels, and `levelNames()` is in
    order.
- **Existing checks, re-run unchanged:** `qmllint`, the `run_preview.py`
  self-test, `motion_check.py`, `dance_check.py`, and the audio unit tests.
- **`tools/charm_check.py` (QML only, runs without the Qt C++ kit):** loads
  `Sheep.qml` in PySide6 with a stand-in `Backend` that has the same `charm`,
  `charmLevels` and `setCharm` interface. It checks that:
  - the pet's collar, Shepard and Settings all show the backend's level;
  - Shepard's slider and Settings' "Choose" button call `setCharm`;
  - a change made in the backend reaches all three;
  - without a `Backend`, the UI still starts at `observe`.
