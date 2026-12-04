# eSheep

### A little companion. A lot less to worry about.

eSheep is a lightweight, autonomous desktop companion designed to help users maintain, organise and protect their computers.

Inspired by the nostalgic desktop companions of the past, eSheep reimagines the virtual desktop pet as something genuinely useful.

Rather than requiring constant commands or user interaction, eSheep quietly operates in the background, observes permitted user behaviour, learns preferences and gradually automates routine computer-management tasks.

**The goal is simple: your computer should take care of more things itself.**

![eSheep Shepard: the sheep on the desktop next to the Shepard window](docs/media/overview.png)

---

## Screenshots

All screenshots and animations use made-up example data (`C:/Users/Example/...`), not a real computer.

| The sheep on your desktop | A tour of Shepard |
| --- | --- |
| ![The sheep walking, dancing and offering help](docs/media/demo-pet.gif) | ![Clicking through the Shepard pages](docs/media/demo-tour.gif) |

| Home | Intelligence (learning map) |
| --- | --- |
| ![Home page with sheep status, computer status and suggestions](docs/media/shepard-home.png) | ![Learning map showing folders, file types and corrections](docs/media/shepard-learning-map.png) |

| Files | System |
| --- | --- |
| ![Files page with groups ready to tidy and loose files](docs/media/shepard-files.png) | ![System page with health score and storage breakdown](docs/media/shepard-system.png) |

| Security | Activity |
| --- | --- |
| ![Security page listing files that caught the sheep's eye](docs/media/shepard-security.png) | ![Activity page with today's moves and undo buttons](docs/media/shepard-activity.png) |

| The Notebook | The Ledger |
| --- | --- |
| ![Notebook with the watched folders](docs/media/notebook.png) | ![Ledger listing every action with undo](docs/media/ledger.png) |

| Offering help | Right-click menu | Dancing |
| --- | --- | --- |
| ![The sheep offering help in a speech bubble](docs/media/pet-help.png) | ![The sheep's right-click menu](docs/media/pet-menu.png) | ![The sheep dancing](docs/media/pet-dancing.png) |

To regenerate these images, run `python tools/readme_shots.py` (needs PySide6 and Pillow). It renders the real QML offscreen against a fake backend and writes to `docs/media/`.

---

## Use it with Kiro

eSheep can hand what it has learned to [Kiro](https://kiro.dev) and get back sorting rules in plain
words. This is optional. eSheep works fully without it.

**You need Kiro CLI.** If you don't have it, download it from **<https://kiro.dev/downloads/>**
(Windows 11; on Windows you can also run `irm 'https://cli.kiro.dev/install.ps1' | iex` in
PowerShell). Then sign in once: open PowerShell, run `kiro-cli login`, and finish in the browser.
If Kiro isn't installed, eSheep tells you this itself and links to the download page.

### In the app (the easy way)

1. Open Shepard (right-click the sheep). In **Settings**, turn **Keep everything on this machine**
   off. It is on by default, and eSheep will not send anything to Kiro while it is on.
2. Go to **Intelligence**, scroll to **Import sorting rules**, and press **Ask Kiro**.
3. eSheep says "Kiro is opening now...", sends Kiro what it has learned, and shows Kiro's answer:
   a short explanation and a list of suggested rules.
4. eSheep tries each rule in a practice folder first. Press **Approve** to teach it the rules, or
   **Cancel**. Nothing is learned and no file moves until you approve.

### From a terminal

```
esheep-handoff --out handoff
kiro-cli
```

Then ask Kiro: *"Read the eSheep handoff in the handoff folder."* `esheep-handoff.exe` is in
the same folder as `eSheepShepard.exe` in the package built from source. It writes five files:

| File | What it is |
| --- | --- |
| `kiro-handoff.json` | The data, for Kiro to read first. |
| `kiro-handoff.md` | The same data, readable by people. |
| `GUIDE.md` | How to read each field, the score formula and the verdict rules. |
| `GLOSSARY.md` | What every term, setting and gap kind means. |
| `KIRO_TASKS.md` | What Kiro should do with each finding, and the rules it must keep. |

The steering file `.kiro/steering/esheep-handoff.md` tells Kiro how to read the folder.

### What Kiro sees

File types, folder names (your home folder is written as `~`), counts, scores and settings.
**Never** file contents, file names or secrets. In the app, Kiro runs with no tools, so it can only
answer in text, and its rules go through the same safety checks and your approval as any rules file.
Details: `docs/SECURITY.md`, section 8.

---

## Core Features

### Intelligent File Management
- Automatically identify and categorise files.
- Learn preferred file organisation patterns.
- Detect duplicate files.
- Identify large files taking up storage.
- Suggest or perform approved file organisation.

### Behavioural Learning
- Learn from repeated user actions.
- Develop personalised organisation preferences.
- Store behavioural patterns locally.
- Improve predictions through user corrections.
- Gradually automate trusted, repetitive tasks.

### Security Monitoring
- Identify potentially suspicious files.
- Monitor selected download locations.
- Flag potentially dangerous file characteristics.
- Provide understandable security notifications.
- Require approval for sensitive operations.

### Computer Health
- Monitor storage usage.
- Identify unnecessary startup applications.
- Provide basic system health information.
- Detect potential maintenance issues.

### Desktop Companion
- Animated virtual sheep.
- Idle, walking, sleeping and reaction animations.
- Minimal desktop presence.
- Contextual notifications.
- Small, unobtrusive interaction interface.

---

## Technology Stack

| Technology | Purpose |
|---|---|
| C++20 | Core application logic |
| Qt 6 | Desktop application framework |
| Qt Quick / QML | User interface and animations |
| CMake | Build configuration |
| SQLite | Local behavioural memory (through Qt's `QSQLITE` driver) |
| Windows APIs | Native operating system integration (WASAPI for music) |
| Git | Version control |

---

## Privacy Philosophy

eSheep is designed around a local-first approach.

- Behavioural memory is stored locally.
- Routine operations do not require cloud AI.
- Users control which locations eSheep can observe.
- Sensitive actions require explicit permission.
- Users can inspect and reset learned preferences.
- No silent deletion or execution of files.
- Asking Kiro for rules is optional and off until you turn off "Keep everything on this machine". It sends file types, folder names and counts, never file contents.

---

## Project Status

eSheep is a working prototype for Windows 10/11. The feature list above is the
goal; this is what the code does today (details in `docs/PROJECT_STATUS.md`):

- **Works:** the desktop sheep and its windows; four permission levels; a local
  SQLite memory; scanning folders you choose; duplicate finding (only if you
  allow file reading); safe, undoable moves; learning where files go when you
  put a loose file somewhere yourself ("Put it in…" on the Files page);
  learning from your answers ("Tidy", "Not there", Undo); importing JSON
  sorting rules after a practice run and your approval; keyword search; a
  Kiro handoff (the "Ask Kiro" button, and a command-line tool that writes the data and guides); free space, what fills your folders and the
  programs that start with Windows (read only), with a health score;
  warnings about programs disguised as documents or sitting in Downloads,
  which you can leave or set aside; a fresh check every 10 minutes; dancing
  to music.
- **Not built:** real antivirus scanning (the warnings are based on names and
  Windows' download mark), changing startup programs, and learning from moves
  you make in Explorer rather than through the Files page. Drag and drop is
  not built.

---

## Running the portable build

1. Unzip `eSheepShepard-<version>-win64.zip` anywhere.
2. Run `eSheepShepard\eSheepShepard.exe`. Nothing needs installing; Qt, the
   MinGW runtime and the SQLite driver are in the folder.
3. Right-click the sheep for its menu. Add a folder in the Notebook, and raise
   the collar to Approve before asking it to move anything.
4. On the Files page, use "Put it in…" on a loose file and pick a folder
   inside a watched folder. The sheep moves it, remembers the file type and
   both folders, and offers matching files under "Ready to tidy" with a score.
   Tidy raises the score; Undo or "Not there" lowers it.
5. On the Intelligence page, the learning map shows what it has learned.
   Click a dot for details, or use "Edit" on a pattern to change its type or
   destination; an edited rule asks again before it acts on its own. Cards
   with a ▸ open for more detail.

eSheep keeps its notes in `%APPDATA%\eSheep\eSheep Shepard\esheep.sqlite`.
Deleting that file resets it. The Kiro handoff is written next to it as
`kiro-handoff.md`.

To hand your notes to Kiro, see **Use it with Kiro** above.

---

## Building from source

Requirements (the versions used):

- Qt 6.8.3 for MinGW 64-bit (`C:\Qt\6.8.3\mingw_64`), with MinGW 13.1.0, CMake
  3.30 and Ninja 1.12 from `C:\Qt\Tools`. aqtinstall can install these:
  `aqt install-qt windows desktop 6.8.3 win64_mingw` and
  `aqt install-tool windows desktop tools_mingw1310`, plus `tools_cmake` and
  `tools_ninja`.
- If Qt is in another folder, change `ESHEEP_QT` in `CMakePresets.json`, or
  pass `-QtDir` to the scripts below.
- Optional, for the QML checks: Python 3.11 with PySide6.

Build and test (from the repository root, in PowerShell):

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/run_tests.ps1
```

This configures and builds the Debug preset `windows` in `build/cmake` and runs
every ctest suite with a 60-second timeout. The log is
`build/cmake/last-test-run.log`. The same steps by hand, with Qt's tools on
`PATH`:

```powershell
cmake --preset windows
cmake --build --preset windows
ctest --preset windows --timeout 60
```

QML checks (with PySide6): `python tools/models_check.py`, `graph_check.py`, `charm_check.py`,
`motion_check.py`, `dance_check.py` and `python tools/run_preview.py --selftest`.

Kiro: `.kiro/hooks/run-tests-on-save.json` runs `tools/run_tests.ps1` whenever
a `.cpp` or `.h` file under `src/` or `tests/` is saved. Phase specs are in
`.kiro/specs/`.

## Making the portable build

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/package_windows.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tools/check_package.ps1
```

The first builds the Release preset `windows-release` in `build/cmake/release`,
runs `windeployqt` (with the QML imports, the compiler runtime and the SQLite
driver) and writes `build/cmake/package/eSheepShepard/` and a zip. The second
checks that every binary only needs DLLs from the package or from Windows, and
runs the audio helper and a database test with Qt and MinGW removed from
`PATH`. It does not open the GUI; try that by hand on a machine without Qt.

---

## Licence

MIT. See `LICENSE`. The portable build also contains Qt (LGPLv3) and the MinGW
runtime libraries, under their own licences.

---

## Vision

I believe the desktop companion deserves another chance.

What was once a small animated character walking across a computer screen can become something much more meaningful: a quiet companion that learns, adapts and takes care of your digital environment.

**eSheep — Your computer has a little guardian.**