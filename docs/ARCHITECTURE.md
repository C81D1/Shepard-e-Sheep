# eSheep — System Architecture

## 1. Overview

eSheep is designed as a modular C++ desktop application with a Qt-based graphical interface.

The architecture separates the desktop companion, operating system integration, filesystem operations, behavioural learning, decision-making and persistent memory.

The application follows a local-first architecture, prioritising lightweight processing and minimal external dependencies.

### Architectural Principles

1. Modularity — Each subsystem has a clearly defined responsibility.
2. Separation of concerns — UI, intelligence and system operations remain independent.
3. Local-first processing — Routine intelligence operates on the user's computer.
4. Low resource usage — Background processing should minimise CPU and memory consumption.
5. Safety — Sensitive operations must pass through permission controls.
6. Extensibility — New capabilities should be added without restructuring the entire application.

---

## 2. High-Level Architecture

The application is divided into the following major subsystems.

### Core Application

Responsible for:
- Application startup and shutdown.
- Initialising application modules.
- Managing subsystem communication.
- Running background processes.
- Managing application lifecycle.

### Sheep System

Responsible for:
- Sheep animations.
- Desktop positioning.
- User interaction.
- Behavioural reactions.
- Contextual notifications.

### Intelligence Engine

Responsible for:
- Identifying repeated patterns.
- Learning user preferences.
- Predicting likely file destinations.
- Generating proposed actions.
- Maintaining confidence scores.

### Filesystem Engine

Responsible for:
- Scanning permitted directories.
- Identifying file types.
- Detecting duplicate files.
- Identifying large files.
- Organising files with user approval.

### Security Engine

Responsible for:
- Monitoring selected filesystem locations.
- Identifying suspicious file characteristics.
- Generating security alerts.
- Enforcing safe-operation boundaries.

### System Monitoring

Responsible for:
- Storage monitoring.
- Basic system health information.
- Startup application visibility.
- Identifying potential maintenance issues.

### Memory System

Responsible for:
- Storing learned preferences.
- Maintaining behavioural history.
- Recording user corrections.
- Persisting application settings.
- Managing local SQLite databases.

---

## 3. Module Relationships

The intended processing flow is:

```text
              eSheep Application
                      |
             Core Application
                      |
        +-------------+-------------+
        |             |             |
     Sheep UI     Background    System Events
                     Service
                      |
               Intelligence Engine
                      |
          +-----------+-----------+
          |           |           |
       Pattern    Preference   Decision
       Learner      Engine      Engine
          |           |           |
          +-----------+-----------+
                      |
               Permission Layer
                      |
          +-----------+-----------+
          |           |           |
      Filesystem   Security    System
        Engine      Engine    Monitor
          |           |           |
          +-----------+-----------+
                      |
                Memory System
                   SQLite
```

This represents the intended architecture, not necessarily the final implementation.

### What is built (Phase 6)

| Box above | Code today |
|---|---|
| Core Application | `src/main.cpp` and `src/Backend.*` (the QML bridge); `core/BackgroundService` asks for a rescan every 10 minutes |
| Sheep UI | QML in `src/ui`: `SheepCharacter.qml` (poses and states), `SheepArt.qml` (drawing), `Sheep.qml` (behaviour) |
| Background service | `core/FileWorker` on its own `QThread` (scan, move, undo, rule checks) |
| Pattern Learner | `intelligence/PatternLearner` records a pattern after the user moves a loose file with "Put it in…"; imported rules add patterns too |
| Preference Engine | `intelligence/PreferenceEngine`: score (accepts+1)/(total+2) |
| Decision Engine | `intelligence/DecisionEngine`: observe, ask or act |
| Permission Layer | `security/PermissionPolicy` and the `permissions` table |
| Filesystem Engine | `filesystem/FileScanner`, `DuplicateDetector`, `FileOrganizer` |
| Security Engine | `security/SecurityMonitor`: warnings from file names, folders and Windows' download mark; run in each scan |
| System Monitor | `system/SystemMonitor`: storage, what fills the watched folders, startup programs (read only), health score; run in each scan |
| Memory System | `memory/Database` (SQLite through Qt's `QSQLITE` driver, schema version 3) |

Music dancing, not shown above, is `src/audio` (the `eSheepAudio` helper) and `MusicBridge`.

---

## 4. Behavioural Learning Architecture

Behavioural learning is one of the defining components of eSheep.

Rather than relying entirely on predefined automation rules, eSheep should gradually learn from repeated user behaviour.

### Learning Pipeline

1. Observation — Record permitted, relevant events.
2. Processing — Identify meaningful actions and patterns.
3. Recognition — Determine whether an action is repeated.
4. Memory — Store the pattern and associated context.
5. Prediction — Estimate what the user may want to do next.
6. Decision — Determine whether to suggest or perform an action.
7. Feedback — Use corrections and approvals to improve future predictions.

### Example

A user repeatedly moves PDF documents from Downloads into Documents.

eSheep identifies the pattern and stores a preference.

When another PDF appears in Downloads, eSheep can predict that Documents is the preferred destination.

As confidence increases, the action may become eligible for automatic execution if the user has authorised it.

### Learning Principles

- Repeated actions should carry more weight than isolated events.
- User corrections should influence future predictions.
- Confidence should be measurable.
- Preferences should be editable and removable.
- Uncertain predictions should not trigger automatic actions.

---

## 5. Memory Architecture

SQLite provides persistent local storage in `esheep.sqlite` in the user's app-data
folder (`%APPDATA%\eSheep\eSheep Shepard` on Windows). The schema is upgraded by
numbered migration steps; it is at version 3.

| Table | Purpose |
|---|---|
| `preferences` | Learned user preferences |
| `behaviour_events` | Relevant observed actions, including `correction` events |
| `file_patterns` | Recognised file organisation patterns, with accepts and total verdicts |
| `action_history` | Completed and proposed actions, with undo data and the suggesting pattern |
| `permissions` | Approved automation capabilities, for example `MoveFile` on `pattern:12` |
| `gap_log` | Things the sheep could not handle, grouped by kind and detail |
| `settings` | Application configuration (UI settings are stored under `ui.`) |
| `schema_version` | The schema version |

The database should remain lightweight and support efficient querying.

---

## 6. Interface Architecture

The interface is developed using Qt Quick and QML.

The sheep should remain the primary visual element.

The UI should support:
- Transparent desktop rendering.
- Frameless desktop window.
- Always-on-top behaviour where appropriate.
- Mouse interaction.
- Animation state transitions.
- Minimal contextual notifications.
- Settings and activity history.

The interface should not resemble a traditional AI chatbot or large system-management dashboard.

---

## 7. Operating System Integration

Windows 10/11 is the initial target platform.

Native Windows APIs and Qt functionality may be used for:
- Filesystem monitoring.
- Storage information.
- Startup application inspection.
- Desktop window behaviour.
- System notifications.

OS-specific functionality should be isolated from the core application wherever practical.

---

## 8. Future Extensibility

Potential future modules include:

- Browser integration.
- Advanced security analysis.
- More sophisticated behavioural models.
- Cross-device preference synchronisation.
- Optional cloud-assisted intelligence.
- Additional operating system support.

These are future possibilities, not requirements for the initial release.