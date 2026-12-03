# eSheep — Development Guide

## 1. Development Overview

eSheep is developed using C++20 and Qt 6, with Windows 10/11 as the initial target platform.

Development follows a modular approach, with individual systems implemented and tested independently before integration.

The initial objective is to produce a functional desktop companion that can observe permitted filesystem activity, learn basic user preferences and perform approved computer-management tasks.

---

## 2. Development Environment

### Required Tools

| Tool | Purpose |
|---|---|
| C++20 compiler | Compile application code |
| Qt 6 | Application framework |
| Qt Creator | Development environment |
| CMake | Build configuration |
| SQLite | Local data storage (Qt's built-in `QSQLITE` driver; no separate install) |
| Git | Source control |

### Configuration used

- Qt 6.8.3 `mingw_64` with MinGW 13.1.0, CMake 3.30.5 and Ninja 1.12.1, installed
  to `C:\Qt` with aqtinstall 3.3.0 (Qt Creator is optional).
- `CMakePresets.json`: `windows` (Debug, `build/cmake`) and `windows-release`
  (Release, `build/cmake/release`). Change `ESHEEP_QT` there if Qt is elsewhere.
- `tools/run_tests.ps1` builds and runs every ctest suite; the Kiro hook
  `.kiro/hooks/run-tests-on-save.json` runs it when a C++ file is saved.
- `tools/package_windows.ps1` makes the portable build and
  `tools/check_package.ps1` checks it.
- QML checks (`tools/*_check.py`, `run_preview.py`) need Python with PySide6;
  `qmllint` comes with PySide6.

---

## 3. Project Structure

```text
eSheep/
│
├── assets/
│   ├── sheep/
│   │   ├── idle/
│   │   ├── walking/
│   │   ├── sleeping/
│   │   └── reactions/
│   ├── icons/
│   └── sounds/
│
├── src/
│   ├── core/
│   ├── intelligence/
│   ├── filesystem/
│   ├── security/
│   ├── system/
│   ├── memory/
│   ├── audio/             the eSheepAudio beat helper
│   └── ui/                QML; components/ holds the reusable pieces
│
├── tests/                 Qt Test suites, one folder per module
├── tools/                 build, package and QML check scripts
├── docs/
├── .kiro/                 specs (one folder per phase) and hooks
├── CMakeLists.txt
├── CMakePresets.json
├── LICENSE
└── README.md
```

The `assets/` folders are empty: the sheep is drawn in QML. The sheep's
animation and behaviour live in `src/ui` (`SheepCharacter.qml`, `SheepArt.qml`,
`Sheep.qml`); app start-up is `src/main.cpp`.

Each module should maintain its own responsibilities and expose clearly defined interfaces.

---

## 4. Implementation Roadmap

> **Note:** the phases actually used differ from this roadmap. They are specified in `.kiro/specs/`: 1 Foundation (module layout, SQLite, permission policy), 2 Memory (tables and migrations), 3 UI models, 4 Files (scanner, duplicates, organiser, undo), 5 Learning (scores, decisions, corrections, gap log, search, rule import, Kiro handoff) and 6 Release (portable build, licence, docs). The desktop companion below was built first, as the QML frontend. System monitoring and security monitoring (roadmap Phase 4) are not built.

### Phase 1 — Desktop Companion

Objectives:
- Initialise the Qt application.
- Create the transparent desktop window.
- Implement the sheep character.
- Add idle and walking animations.
- Implement basic mouse interactions.
- Support background operation.

Expected result: A working virtual sheep on the Windows desktop.

### Phase 2 — Filesystem Integration

Objectives:
- Scan selected directories.
- Identify file types.
- Identify large files.
- Detect duplicate files.
- Generate proposed folder structures.
- Implement safe file-moving operations.
- Record completed operations.

Expected result: eSheep can meaningfully organise selected files.

### Phase 3 — Behavioural Learning

Objectives:
- Establish local SQLite storage.
- Record relevant permitted events.
- Identify repeated file-management patterns.
- Develop preference recognition.
- Implement confidence scoring.
- Generate predicted file destinations.
- Incorporate user corrections.

Expected result: eSheep begins adapting to user preferences.

### Phase 4 — System Monitoring and Security

Objectives:
- Monitor storage usage.
- Identify potentially unnecessary startup applications.
- Implement basic suspicious-file checks.
- Provide understandable alerts.
- Introduce permission controls.

Expected result: eSheep can monitor basic computer health and identify potential risks.

### Phase 5 — Integration and Polish

Objectives:
- Connect all major subsystems.
- Improve sheep animations.
- Refine notifications.
- Implement action history.
- Test performance.
- Fix integration issues.
- Prepare a demonstration build.

Expected result: A cohesive desktop companion suitable for demonstration.

---

## 5. Coding Standards

### General Principles

- Use modern C++20 features where appropriate.
- Prefer clear and descriptive naming.
- Keep classes focused on one responsibility.
- Avoid unnecessary dependencies.
- Use RAII for resource management.
- Handle errors explicitly.
- Avoid blocking the UI thread.
- Use asynchronous processing for longer operations.

### Naming Conventions

| Element | Convention | Example |
|---|---|---|
| Classes | PascalCase | FileScanner |
| Functions | camelCase | scanDirectory |
| Variables | camelCase | fileCount |
| Constants | UPPER_SNAKE_CASE | MAX_SCAN_DEPTH |
| Header files | .h | FileScanner.h |
| Implementation files | .cpp | FileScanner.cpp |
| QML components | PascalCase | Sheep.qml |

### Module Independence

Modules should communicate through defined interfaces rather than directly depending on unrelated implementation details.

---

## 6. Testing Strategy

Testing should occur throughout development.

What exists: 15 ctest suites (`tests/`), covering the audio analyser, the
permission policy, the database and migrations, UI settings and view models,
the real `Backend` with its worker thread, the scanner, duplicate detector and
organiser (with real links, junctions and locked files), learning, rule import,
the handoff, and the system and security monitors (`tst_monitors`). The QML is
checked with PySide6 scripts in `tools/`.

The full case catalogue, including manual cases and cases for features that are
not built yet, is in `docs/TEST_CASES.md`.

### Filesystem Tests
- Correct file classification.
- Duplicate detection accuracy.
- Correct destination selection.
- Safe file-moving behaviour.
- Handling of inaccessible files.

### Intelligence Tests
- Pattern recognition.
- Preference persistence.
- Confidence scoring.
- Handling of conflicting preferences.
- User correction handling.

### Memory Tests
- Database initialisation.
- Data persistence.
- Preference retrieval.
- Database error handling.

### Integration Tests
- UI responsiveness.
- Background operation.
- Module communication.
- Permission enforcement.
- Recovery from errors.

Use temporary test directories rather than real user folders during development.

---

## 7. Performance Goals

eSheep should remain lightweight.

Priorities:
- Minimal background CPU usage.
- Efficient filesystem event handling.
- Limited unnecessary disk access.
- Lightweight local storage.
- Non-blocking UI operations.
- Avoid unnecessary background polling.

Performance should be measured rather than assumed.

---

## 8. Hackathon Development Priorities

Under a limited development schedule, prioritise working functionality over feature quantity.

### Essential
- Working animated sheep.
- Functional filesystem scanning.
- File organisation.
- Local behavioural memory.
- Basic preference learning.
- Permission-controlled automation.

### Secondary
- System health monitoring.
- Security alerts.
- Activity history.
- Undo functionality.

### Future Development
- Browser extension.
- Advanced machine learning.
- Cloud integrations.
- Voice interaction.
- Cross-platform support.

Do not sacrifice application stability to implement optional features.