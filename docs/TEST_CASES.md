# eSheep — Test Case Catalog

_Companion to `docs/DEVELOPMENT.md` §6. This document is a catalogue of test
cases, not test code. It describes what to verify for each feature. Cases marked
`Future` describe intended behaviour that is **not implemented yet**; today
those cases verify the documented empty state instead._

## 1. How to use this catalogue

### 1.1 ID and status scheme

| Prefix | Feature | Module / source |
|---|---|---|
| `INT` | Intelligence and learning | `src/intelligence/`, `Backend::notThere`, `FileWorker` |
| `MEM` | Memory (SQLite) | `src/memory/Database` |
| `FSM` | Filesystem monitoring / scanning | `src/filesystem/FileScanner`, `core/FileWorker` |
| `FORG` | Filesystem operations (moves, undo) | `src/filesystem/FileOrganizer` |
| `SEC` | Permission policy | `src/security/PermissionPolicy` |
| `UI` | Backend / QML integration | `src/Backend`, `src/core/ViewModels`, `src/ui` |
| `PET` | Desktop companion, motion, music | `src/ui`, `src/audio`, `MusicBridge` |
| `HAN` | Kiro handoff | `src/core/Handoff` |
| `REL` | Build, package, performance, recovery | `tools/`, CMake presets |
| `FUT` | Not built / future behaviour | empty stubs, intended roadmap |

- **Priority:** `P0` must pass before release; `P1` core behaviour; `P2` polish
  or low-risk edge case.
- **Coverage column:** the nearest existing automated suite, `Manual` when a
  human/UI is needed, or `Future` when the module is a stub.
- **Expected results are written against the code as it exists today.** Where
  the intended product differs, the row says so explicitly.

### 1.2 Mandatory fixtures

Never test against real personal folders or the real user database.

| Fixture | Definition |
|---|---|
| `TEMP-ROOT` | A unique folder under `%TEMP%\esheep-tests\<case-id>`, containing `Inbox`, `Downloads`, `Documents`, `Photos` and `eSheep Review`. |
| `WATCH-1` | The canonical path of `TEMP-ROOT`, added through the Notebook, with `never_read_contents = true` unless the case says otherwise. |
| `TEST-DB` | A throwaway `esheep.sqlite` in `TEMP-ROOT\db`. For GUI runs, back up and restore `%APPDATA%\eSheep\eSheep Shepard\esheep.sqlite`. |
| `COLLAR` | The charm level: `observe`, `suggest`, `approve`, `automate`. Default is `observe`. |
| `SAMPLE` | Small text files in `Inbox` with distinct suffixes and known content, e.g. `a.pdf`, `b.txt`, `c.jpg`. |
| `RULES` | A JSON rules file using only `version`, `description`, `rules`, `name`, `extensions`, `source`, `destination`. |

### 1.3 Key constants to assert

| Constant | Value | Source |
|---|---|---|
| Schema version | `3` | `Database::schemaVersion` |
| Score formula | `(accepts + 1) / (total + 2)` | `PreferenceEngine::score` |
| Score, no verdicts | `0.5` | `score(0, 0)` |
| Ask threshold | `0.6` | `DecisionEngine::askThreshold` |
| Act threshold | `0.9`, and `examples >= 10` | `DecisionEngine::actThreshold`, `minExamplesToAct` |
| Imported-pattern starting score | `0.67` (one accept) | `RuleImport::apply` |
| Max rule file size | `256 * 1024` bytes | `RuleImport::maxBytes` |
| Max rules / name / extensions / path | `100 / 80 / 20 / 200` | `RuleImport` constants |
| Scanner defaults | depth `8`, `20000` files | `ScanOptions` |
| Review folder name | `eSheep Review` | `FileScanner::reviewFolderName` |
| Settings prefix | `ui.` | `UiSettings::storagePrefix` |
| Max sheep name | 40 characters after trimming | `UiSettings::maxNameLength` |

### 1.4 Running the automated part

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/run_tests.ps1
python tools/models_check.py
python tools/charm_check.py
python tools/motion_check.py
python tools/dance_check.py
python tools/run_preview.py --selftest
powershell -NoProfile -ExecutionPolicy Bypass -File tools/package_windows.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tools/check_package.ps1
```

Do not run destructive manual cases on real user data. Use `TEMP-ROOT` only.

---

## 2. Intelligence (`INT`)

| ID | Case | Steps | Expected | P | Coverage |
|---|---|---|---|---|---|
| INT-001 | Score with no verdicts | Call `score(0, 0)`. | `0.5`. | P0 | `tst_learning` |
| INT-002 | Score after one accept | Call `score(1, 1)`. | `0.67` (2/3). | P0 | `tst_learning` |
| INT-003 | Score after only rejections | Call `score(0, 3)`. | `0.25`; confidence falls. | P1 | `tst_learning` |
| INT-004 | Mixed verdicts | Call `score(2, 4)`. | `0.5`. | P1 | `tst_learning` |
| INT-005 | Score just above act threshold | Call `score(9, 9)`. | `0.909` or greater; needs 10 examples to act. | P1 | `tst_learning` |
| INT-006 | Score with all accepts | Call `score(10, 10)`. | `0.917` (11/12); clamped below 1. | P1 | `tst_learning` |
| INT-007 | Clamp accepts above total | Call `score(50, 2)`. | Treated as `score(2, 2)` = `0.75`. | P2 | `tst_learning` |
| INT-008 | Clamp negative total | Call `score(1, -5)`. | Treated as `total = 0` = `1.0`. | P2 | `tst_learning` |
| INT-009 | Accept updates the pattern | `recordOutcome(db, id, true)` on a known pattern. | `accepts` and `total` increment; `confidence` equals new score; returns `true`. | P0 | `tst_learning` |
| INT-010 | Rejection writes a correction | `recordOutcome(db, id, false)`. | Counts update, and a `correction` behaviour event exists with types/folders only. | P0 | `tst_learning`, `tst_memory_tables` |
| INT-011 | Unknown pattern | Call `recordOutcome` with a missing id. | Returns `false`; no event or row added. | P1 | `tst_learning` |
| INT-012 | Closed database | Call `recordOutcome` after `db.close()`. | Returns `false`; no partial write. | P1 | `tst_learning` |
| INT-013 | Observe verdict | `decide(0.59, 3, approve, true)`. | `Observe`. | P0 | `tst_learning` |
| INT-014 | Ask at lower threshold | `decide(0.6, 3, approve, true)`. | `Ask`. | P0 | `tst_learning` |
| INT-015 | Ask just below act | `decide(0.89, 10, automate, true)`. | `Ask`. | P1 | `tst_learning` |
| INT-016 | Act with all gates satisfied | `decide(0.9, 10, automate, true)`. | `Act`. | P0 | `tst_learning` |
| INT-017 | No grant downgrades Act | Same score/examples at `automate` with `authorisedBefore = false`. | `Ask`, never `Act`. | P0 | `tst_learning` |
| INT-018 | Lower collar downgrades Act | Score `0.95`, 12 examples, level `approve`, granted. | `Ask`. | P0 | `tst_learning` |
| INT-019 | Too few examples | Score `0.99`, 9 examples, `automate`, granted. | `Ask`. | P0 | `tst_learning` |
| INT-020 | Suggestions denied | Score `0.7`, level `observe`, granted. | `Observe` (policy denies `ShowSuggestion`). | P0 | `tst_learning` |
| INT-021 | Unknown level in decision | Cast an invalid level into `decide`. | Treated as `Observe`; verdict follows Observe rules. | P2 | `tst_learning` |
| INT-022 | Verdict names | Call `name()` for each verdict. | Exact strings `observe`, `ask`, `act`. | P1 | `tst_learning` |
| INT-023 | Learn from "Put it in…" | In `TEMP-ROOT`, move `Inbox/a.pdf` to `Documents` with `learn_from_moves = true`. | File moves; pattern `(pdf, Inbox, Documents)` with `accepts=1`, `total=1`, score `0.67`, verdict `Ask`. | P0 | `tst_backend`, Manual |
| INT-024 | Learning disabled | Repeat with `learn_from_moves = false`. | Move succeeds; no pattern or event is added. | P0 | `tst_backend`, Manual |
| INT-025 | Tidy reinforces | Add a second `pdf` in `Inbox`, use "Tidy" on the group. | Verdict recorded; score rises; `learningConfidence` and learned-pattern row update. | P0 | `tst_backend`, Manual |
| INT-026 | "Not there" corrects | On the ready-to-tidy group, choose "Not there". | Rejection recorded; score drops; group disappears until next scan. | P0 | `tst_backend`, Manual |
| INT-027 | Undo corrects | Tidy a group, then undo from the Ledger. | Move reversed; rejection recorded; pattern score drops. | P0 | `tst_backend`, Manual |
| INT-028 | Confirm pattern | Click "That's right" on a pattern. | `confirmed = true` in DB and view model. | P1 | `tst_backend`, Manual |
| INT-029 | Forget one pattern | Click "Forget" on a pattern. | Pattern and its UI row disappear; other patterns remain. | P1 | `tst_backend`, Manual |
| INT-030 | Forget everything | Use "Forget everything". | Patterns, preferences and behaviour events cleared; actions and gaps remain. | P0 | `tst_backend`, Manual |
| INT-031 | Automation eligibility | Call `allowAutomation(id)` on a pattern with score `0.95` and 12 examples. | Active `MoveFile` grant with scope `pattern:<id>`. | P0 | `tst_backend` |
| INT-032 | Automation refusal | Call `allowAutomation` on score `0.7` or fewer than 10 examples. | Returns `false`; no grant. | P0 | `tst_backend` |
| INT-033 | Stop automation | Call `stopAutomation(id)`. | Grant revoked; decision returns `Ask` even at `automate`. | P1 | `tst_backend` |
| INT-034 | Collar still gates automation | Grant exists but collar is `approve`. | No automatic move; user approval still required. | P0 | `tst_backend`, Manual |
| INT-035 | Valid rule import | Import `RULES` with one safe rule. | `pendingImport.state = ready`; `ruleCount`, `names`, `matches` populated. | P0 | `tst_ruleimport`, `tst_backend` |
| INT-036 | Malformed JSON | Import invalid JSON / wrong version. | `state = rejected`, error lines present; no patterns. | P0 | `tst_ruleimport` |
| INT-037 | Oversized rule file | Import a file larger than `maxBytes`. | Rejected before full read; error mentions size. | P1 | `tst_ruleimport` |
| INT-038 | Too many rules | Import 101 rules. | Rejected; error mentions the rule limit. | P1 | `tst_ruleimport` |
| INT-039 | Unknown key | Add `{"command":"..."}` to a rule. | Rejected by the closed key set; nothing learned. | P0 | `tst_ruleimport` |
| INT-040 | Rule text is data only | Use shell-like text in `name` and `extensions`. | Stored as text; no process is started; paths stay inside watched folders. | P0 | `tst_ruleimport` |
| INT-041 | Unsafe path in rule | `source: "../"`, absolute path, drive letter, or `eSheep Review`. | Rejected; no practice move and no pattern. | P0 | `tst_ruleimport` |
| INT-042 | Practice folder must be empty | Put a file in the practice folder before checking. | Check fails with a clear error; user file is untouched. | P1 | `tst_ruleimport` |
| INT-043 | Practice uses real organiser | Practise a valid rule. | Sample files move inside the practice folder only; failures listed. | P1 | `tst_ruleimport` |
| INT-044 | Preview does not move | Call `preview` on scanned files. | Returns match count; source and destination files unchanged. | P0 | `tst_ruleimport` |
| INT-045 | Approve import | Check rules, then `approveImport()`. | Patterns created in every watched folder, each with one accept (score `0.67`, `Ask`). | P0 | `tst_ruleimport`, `tst_backend` |
| INT-046 | Cancel import | Check rules, cancel, then call `approveImport()`. | No patterns added; state returns to `none`. | P1 | `tst_backend` |
| INT-047 | Patterns this week | Mix patterns with `lastSeen` inside and outside 7 days. | `patternsThisWeek` counts only the recent ones. | P1 | `tst_viewmodels` |
| INT-048 | Mean learning confidence | Mix scores `1.0`, `0.5`, `0.0`. | `learningConfidence = 0.5`; zero patterns gives `0`. | P1 | `tst_viewmodels` |
| INT-049 | Multi-keyword search | Search two words that appear in different fields. | Only hits containing both words (AND), case-insensitive. | P1 | `tst_learning`, `tst_backend` |
| INT-050 | Literal wildcards in search | Search for `%` and `_`. | Treated literally, not as SQL wildcards. | P1 | `tst_learning` |
| INT-051 | Gap log grouping | Note the same `no_rule` detail three times. | One row with `count = 3` and first/last times. | P1 | `tst_learning` |
| INT-052 | Gap kinds | Trigger blocked, refused, unreadable and import-rejected paths. | Each kind appears with a short type/folder/detail note, never file contents. | P1 | `tst_learning` |
| INT-053 | Offline intelligence | Disconnect the network and repeat learning, import and search. | All work; no external request is attempted. | P1 | Manual |
| INT-054 | Conflicting preferences | Accept then reject the same pattern repeatedly. | Score moves towards `0.5`; verdict returns to `Observe` when below `0.6`. | P2 | `tst_learning` |

---

## 3. Memory (`MEM`)

| ID | Case | Steps | Expected | P | Coverage |
|---|---|---|---|---|---|
| MEM-001 | Fresh database | Open `TEST-DB` that does not exist. | Created with schema version `3` and all tables. | P0 | `tst_database` |
| MEM-002 | Default path | Call `Database::defaultPath()`. | `%APPDATA%\eSheep\eSheep Shepard\esheep.sqlite` on Windows. | P1 | `tst_database` |
| MEM-003 | Named connections | Open two `Database` objects on two files. | Both are open simultaneously; writes stay in their own file. | P1 | `tst_database` |
| MEM-004 | Reopen and persist | Write settings/patterns, close, reopen. | All rows survive. | P0 | `tst_database`, `tst_memory_tables` |
| MEM-005 | Corrupt file | Point `open()` at a non-SQLite file. | Returns `false`; `lastError()` is non-empty. | P1 | `tst_database` |
| MEM-006 | Locked or unwritable DB | Open a path in a read-only folder. | Returns `false`; no partial schema created. | P1 | `tst_database` |
| MEM-007 | Migration from v1 | Open a v1 database containing settings. | Upgraded to `3`; old rows preserved. | P0 | `tst_migrations` |
| MEM-008 | Migration from v2 | Open a v2 database with patterns. | `accepts`/`total` added; existing confidence and rows preserved. | P0 | `tst_migrations` |
| MEM-009 | Reopen migrated DB | Open a v1 DB, close, open again. | `storedSchemaVersion() = 3`; migrations do not rerun. | P1 | `tst_migrations` |
| MEM-010 | Newer schema refused | Open a DB stamped version `99`. | `open()` fails; file bytes unchanged. | P0 | `tst_migrations` |
| MEM-011 | Missing setting | `setting("missing", &ok)`. | Empty string and `ok = false`. | P1 | `tst_database` |
| MEM-012 | Setting round trip | `setSetting("k", "v")`, then read; overwrite with `"v2"`. | Latest value returned; `ok = true` both times. | P0 | `tst_database` |
| MEM-013 | Closed / null DB | Read and write settings on closed and null databases. | Reads give defaults/empty; writes return `false`. | P1 | `tst_database` |
| MEM-014 | Preference upsert | Set `(destination, pdf, Documents)` twice. | One row, latest value and confidence. | P0 | `tst_memory_tables` |
| MEM-015 | Preference ordering | Add categories `z`, `a` and keys. | `preferences()` ordered by category then key; category filter works. | P1 | `tst_memory_tables` |
| MEM-016 | Remove preferences | Remove one preference, then `clearPreferences()`. | Target removed; then list empty. | P1 | `tst_memory_tables` |
| MEM-017 | Event append | Add three events with explicit times. | `events()` newest first; ids are unique. | P0 | `tst_memory_tables` |
| MEM-018 | Event filters | Add events across two days. | `events(limit, since)` honours both filters; `limit <= 0` returns all. | P1 | `tst_memory_tables` |
| MEM-019 | Remove events | Remove one event, then clear all. | `event(id)` returns nothing; list empty. | P1 | `tst_memory_tables` |
| MEM-020 | Event privacy | Inspect a stored move/correction event. | Only kind, file type, source/destination folders and short detail; no contents. | P0 | `tst_memory_tables` |
| MEM-021 | Pattern creation | `recordPattern(pdf, Inbox, Documents)` twice. | One row with `occurrences = 2`; `lastSeen` updated. | P0 | `tst_memory_tables` |
| MEM-022 | Pattern ordering | Give patterns 1, 5 and 3 occurrences. | `patterns()` sorted by occurrences descending. | P1 | `tst_memory_tables` |
| MEM-023 | Update pattern | `updatePattern(id, 0.8, true)`. | Confidence `0.8`, `confirmed = true`. | P1 | `tst_memory_tables` |
| MEM-024 | Atomic verdict | `addPatternVerdict(id, true, 0.75)`. | Counts and score change together; no half-written row. | P0 | `tst_memory_tables` |
| MEM-025 | Remove patterns | Remove one pattern, then clear all. | Pattern lookup fails; UI model would be empty. | P1 | `tst_memory_tables` |
| MEM-026 | Gap grouping | Note `no_rule` with the same detail twice. | One `GapEntry`, `count = 2`, first and last times set. | P0 | `tst_memory_tables` |
| MEM-027 | Gap ordering and limit | Add gaps with different times. | `gaps(limit)` newest first, capped by limit. | P1 | `tst_memory_tables` |
| MEM-028 | Clear gaps | `clearGaps()` then `gaps()`. | Empty list. | P2 | `tst_memory_tables` |
| MEM-029 | Record move | `recordMove` with empty source or destination. | Returns `-1`; no action row. | P0 | `tst_memory_tables` |
| MEM-030 | Action ordering | Record moves with explicit times. | `actions()` newest first; limit honoured. | P1 | `tst_memory_tables` |
| MEM-031 | Action status | `setActionStatus` to Completed, Failed and Rejected. | Status and timestamps updated; `Undone` rejected by this method. | P0 | `tst_memory_tables` |
| MEM-032 | Undo data | `undoMove(id)` on a completed move. | `{ from: destination, to: source }`. | P0 | `tst_memory_tables` |
| MEM-033 | Mark undone twice | `markUndone(id)` twice. | First returns `true`, second `false`; `undoneAt` unchanged. | P0 | `tst_memory_tables` |
| MEM-034 | Link action to pattern | `setActionPattern` with a missing pattern id. | Returns `false`; existing link unchanged. | P1 | `tst_memory_tables` |
| MEM-035 | Remove action | `removeAction(id)` then `action(id)`. | No row; undo no longer available. | P2 | `tst_memory_tables` |
| MEM-036 | Grant and re-grant | Grant `MoveFile` for `pattern:12`, revoke, grant again. | New active row; `isAuthorised()` true again. | P0 | `tst_memory_tables` |
| MEM-037 | Unknown action grant | Grant an out-of-range action. | Returns `-1`; `isAuthorised()` false. | P1 | `tst_memory_tables` |
| MEM-038 | Active grant check | Compare `isAuthorised` before and after revoke. | False after revoke even though the row remains. | P0 | `tst_memory_tables` |
| MEM-039 | Status name round trip | Convert every `ActionStatus` to text and back. | Exact stable strings; invalid text gives no value. | P1 | `tst_database` |
| MEM-040 | Search all kinds | Add an action, pattern, preference and gap with a shared word. | `search(word)` returns four hits with kinds `activity`, `pattern`, `preference`, `gap`. | P0 | `tst_learning` |
| MEM-041 | Search case and limit | Search with different case and `limit = 2`. | Case-insensitive; at most two hits. | P1 | `tst_learning` |
| MEM-042 | UI settings persistence | Save every `ui.*` key, reload. | Valid stored values returned; defaults fill missing keys. | P0 | `tst_uisettings` |
| MEM-043 | Invalid stored settings | Hand-edit stored values to garbage. | Loader falls back to defaults instead of crashing. | P1 | `tst_uisettings` |
| MEM-044 | Database file location | Start the portable build, change a setting, restart. | Same DB file is used; value survives. | P0 | Manual |
| MEM-045 | Reset by deleting DB | Delete `esheep.sqlite` while the app is closed, restart. | Fresh defaults and empty models; handoff file is not required. | P1 | Manual |
| MEM-046 | Concurrent writers | Worker scan and UI change settings at the same time. | No locked-DB error; busy timeout allows writes to complete. | P1 | `tst_backend`, Manual |

---

## 4. Filesystem monitoring / scanning (`FSM`)

_There is no active `QFileSystemWatcher` today. "Monitoring" means scan on
startup and on relevant setting/folder/permission changes, on the worker
thread. Cases for a live watcher are in §10 and are marked `Future`._

| ID | Case | Steps | Expected | P | Coverage |
|---|---|---|---|---|---|
| FSM-001 | Add a valid watched folder | Add `TEMP-ROOT` in the Notebook. | Canonical path stored under `ui.watched_folders`; row visible. | P0 | `tst_backend`, Manual |
| FSM-002 | Add missing folder | Add a path that does not exist. | Rejected; no duplicate row; settings unchanged. | P0 | `tst_filescanner` |
| FSM-003 | Add a link as watched folder | Add a junction or symlink to a real folder. | Rejected by `validateWatchedFolder()`. | P0 | `tst_filescanner` |
| FSM-004 | Add drive root | Try `C:\`. | Rejected. | P0 | `tst_filescanner` |
| FSM-005 | Add Windows folder | Try `C:\Windows`. | Rejected. | P0 | `tst_filescanner` |
| FSM-006 | Add Program Files | Try a path under `Program Files`. | Rejected. | P0 | `tst_filescanner` |
| FSM-007 | Canonicalisation | Add a path with mixed separators and `..`. | Stored path is canonical with `/` separators. | P1 | `tst_filescanner` |
| FSM-008 | Duplicate watched folder | Add the same folder twice, once with different separators. | Only one entry; no scan duplication. | P1 | `tst_backend`, Manual |
| FSM-009 | Remove watched folder | Remove `TEMP-ROOT`. | Folder gone from settings and from later scans. | P0 | `tst_backend`, Manual |
| FSM-010 | Paths inside permission root | `isInside()` on the root and a subfolder. | `true` for both. | P0 | `tst_filescanner` |
| FSM-011 | Path outside root | `isInside()` on a sibling folder. | `false`. | P0 | `tst_filescanner` |
| FSM-012 | Dot-dot refusal | `isInside()` with `..` after cleaning. | Refused (canonical check); no path escape. | P0 | `tst_filescanner` |
| FSM-013 | Non-existent path | `isInside()` on a file that does not exist yet. | Nearest existing parent is resolved; answer matches that parent. | P1 | `tst_filescanner` |
| FSM-014 | File type detection | Scan `a.PDF`, `b.txt`, `noext`. | Types `pdf`, `txt`, empty string. | P0 | `tst_filescanner` |
| FSM-015 | Metadata only | Scan a file locked with an exclusive handle. | File is listed with size/date; no open-for-read is required. | P0 | `tst_filescanner` |
| FSM-016 | Hidden files | Put a hidden file in `Inbox`. | Not listed. | P1 | `tst_filescanner` |
| FSM-017 | Hidden folders | Put files in a hidden subfolder. | Not listed. | P1 | `tst_filescanner` |
| FSM-018 | Junction inside watched folder | Create a junction pointing outside the root. | Not traversed; a `link:` reason appears in `skipped`. | P0 | `tst_filescanner` |
| FSM-019 | Symlink file | Create a symlink to a real file inside the root. | Not returned as a normal file. | P0 | `tst_filescanner` |
| FSM-020 | Shortcut file | Create a `.lnk` shortcut. | Treated as a link, not followed. | P1 | `tst_filescanner` |
| FSM-021 | Review folder skipped | Put files in `eSheep Review`. | Scanner never lists that folder. | P0 | `tst_filescanner` |
| FSM-022 | Overlapping watched folders | Add `TEMP-ROOT` and `TEMP-ROOT\Inbox`. | Each file appears once, not twice. | P1 | `tst_filescanner` |
| FSM-023 | Max depth | Set `maxDepth = 2` with files three levels down. | Deeper files not returned. | P1 | `tst_filescanner` |
| FSM-024 | Max files | Set `maxFiles = 5` with 20 files. | At most five files; `truncated = true`. | P1 | `tst_filescanner` |
| FSM-025 | Duplicate check off by default | Scan two identical files with default settings. | `duplicates` empty; `duplicateCheckOff = true`; no hashing. | P0 | `tst_backend`, Manual |
| FSM-026 | Enable content reading | Turn `never_read_contents` off and rescan. | `duplicateCheckOff = false`; identical files grouped as duplicates; unreadable-file or truncation messages still apply. | P0 | `tst_backend`, Manual |
| FSM-027 | Different content, same size | Two files with equal size but different bytes. | Not reported as duplicates. | P0 | `tst_duplicatedetector` |
| FSM-028 | Duplicate outside watched folder | Identical file outside the root. | Never reported. | P0 | `tst_duplicatedetector` |
| FSM-029 | Loose files | Put `a.pdf` directly in `Inbox` and a pattern-matching file in `Documents`. | Loose list contains only files directly in the watched folder not covered by a pattern. | P0 | `tst_backend`, Manual |
| FSM-030 | Scan on startup | Start the app with one watched folder. | `scanning` goes true then false; `filesChanged` emitted; files appear. | P0 | `tst_backend`, Manual |
| FSM-031 | Rescan after folder added | Add a folder while running. | New files appear without restarting. | P0 | `tst_backend`, Manual |
| FSM-032 | Rescan after folder removed | Remove a folder while running. | Its files disappear from all lists. | P1 | `tst_backend`, Manual |
| FSM-033 | Rescan after permission change | Raise the collar from `observe` to `approve`. | Suggestions can appear; scan results refresh. | P1 | `tst_backend`, Manual |
| FSM-034 | Manual rescan | Click "Look again" / call `rescan()`. | Fresh results; message updated. | P1 | Manual |
| FSM-035 | Worker thread responsiveness | Scan a large `TEMP-ROOT` and interact with a window. | UI stays responsive; work runs on `m_fileThread`. | P0 | `tst_backend`, Manual |
| FSM-036 | Queued rescans | Trigger several rescans quickly. | Requests coalesce via `m_rescanPending`; final state matches disk. | P1 | `tst_backend` |
| FSM-037 | Scan failure message | Point a watched folder at a path that becomes inaccessible. | `filesMessage` explains the problem; no crash. | P1 | Manual |
| FSM-038 | Keep both | Use "Keep both" on a duplicate. | That duplicate is hidden for this session only. | P1 | `tst_backend`, Manual |
| FSM-039 | Keep both after restart | Restart after "Keep both". | Duplicate is visible again. | P2 | Manual |
| FSM-040 | New file after scan | Add `new.txt` to `Inbox`, then rescan. | `new.txt` appears in the loose-files list. | P0 | Manual |
| FSM-041 | Renamed file after scan | Rename `a.pdf` to `z.pdf`, then rescan. | Old path gone; new path listed. | P1 | Manual |
| FSM-042 | Deleted file after scan | Delete `b.txt` from `TEMP-ROOT`, then rescan. | No stale entry; no crash. | P1 | Manual |
| FSM-043 | Folder deleted while running | Delete the watched folder itself. | Scan reports an error; no stale file actions offered. | P1 | Manual |
| FSM-044 | External Explorer move | Move a file in Explorer from `Inbox` to `Documents`. | No pattern is learned (documented limitation); rescan shows it in the new place. | P0 | Manual |
| FSM-045 | No excessive polling | Leave the app idle with a watched folder. | No repeated full scans; disk activity returns to idle. | P1 | Manual |
| FSM-046 | Disk full during hash | Fill the volume while hashing duplicates. | Error reported; no file changed; no crash. | P2 | Manual |

---

## 5. Filesystem operations (`FORG`)

| ID | Case | Steps | Expected | P | Coverage |
|---|---|---|---|---|---|
| FORG-001 | Happy-path move | Move `Inbox/a.pdf` into `Documents` at `approve`, approved. | File arrives; action row Completed; summary has no file contents. | P0 | `tst_fileorganizer` |
| FORG-002 | Source outside watched folders | Try to move a file from outside `TEMP-ROOT`. | Refused; nothing written. | P0 | `tst_fileorganizer` |
| FORG-003 | Destination outside watched folders | Try to move into a sibling of `TEMP-ROOT`. | Refused. | P0 | `tst_fileorganizer` |
| FORG-004 | Destination created | Move into a missing subfolder of `TEMP-ROOT`. | Folder created; file moved. | P1 | `tst_fileorganizer` |
| FORG-005 | Name conflict | Put `a.pdf` in both source and destination. | Destination gets `a (2).pdf`; existing file untouched. | P0 | `tst_fileorganizer` |
| FORG-006 | Free-name sequence | Create `a (2).pdf` and `a (3).pdf`. | New copy becomes `a (4).pdf`. | P1 | `tst_fileorganizer` |
| FORG-007 | Free-name exhaustion | Create names up to `(999)`. | `freeName()` returns empty; move refused. | P2 | `tst_fileorganizer` |
| FORG-008 | Source is a link | Try to move a junction/symlink. | Refused. | P0 | `tst_fileorganizer` |
| FORG-009 | Destination is a link | Destination folder is a junction. | Refused. | P0 | `tst_fileorganizer` |
| FORG-010 | Cross-drive move | Destination on another volume. | Refused; same-volume rename only. | P0 | `tst_fileorganizer` |
| FORG-011 | Observe denies move | Move at `observe`, user approved. | Refused by policy. | P0 | `tst_fileorganizer` |
| FORG-012 | Suggest denies move | Move at `suggest`, user approved. | Refused by policy. | P0 | `tst_fileorganizer` |
| FORG-013 | Approve needs user approval | Move at `approve` with `userApproved = false`. | Refused. | P0 | `tst_fileorganizer` |
| FORG-014 | Automate with grant | Move at `automate` with a matching grant. | Allowed without a fresh approval. | P0 | `tst_fileorganizer` |
| FORG-015 | Automate without grant | Move at `automate`, no grant, no approval. | Refused / requires approval. | P0 | `tst_fileorganizer` |
| FORG-016 | No database | Construct organiser with null/closed DB. | Move refused: unrecordable moves are not made. | P0 | `tst_fileorganizer` |
| FORG-017 | Proposed before rename | Watch action_history during a move. | A `proposed` row exists before the file is renamed, then Completed. | P1 | `tst_fileorganizer` |
| FORG-018 | Move duplicate to review | Use `moveToReview()` on an extra copy. | File lands in `<watched>/eSheep Review`; original copy untouched. | P0 | `tst_fileorganizer` |
| FORG-019 | Review folder for outside path | Call `reviewFolderFor()` on a file outside roots. | Empty string. | P2 | `tst_fileorganizer` |
| FORG-020 | Undo a move | `undo(actionId, approve, true)`. | File back at source; status Undone; `undoneAt` set. | P0 | `tst_fileorganizer` |
| FORG-021 | Undo when source occupied | Put a new file at the original path, then undo. | Refused; both files intact. | P0 | `tst_fileorganizer` |
| FORG-022 | Undo when moved file missing | Delete the moved file, then undo. | Refused with clear error. | P0 | `tst_fileorganizer` |
| FORG-023 | Undo at Observe | Try undo at `observe`. | Refused by policy. | P1 | `tst_fileorganizer` |
| FORG-024 | Undo twice | Undo the same action again. | Second call fails; no duplicate restore. | P0 | `tst_fileorganizer` |
| FORG-025 | Locked source file | Hold an exclusive handle on the source, then move. | Fails cleanly; no lost bytes; error message shown. | P0 | `tst_fileorganizer` |
| FORG-026 | No silent deletion | Search the code/UI for a delete action. | No delete operation exists; duplicates go to review instead. | P0 | `tst_fileorganizer`, Manual |
| FORG-027 | Failed move leaves no orphan | Force a failure after the proposed row. | Action marked Failed/Rejected; no Completed row for a missing file. | P1 | `tst_fileorganizer` |

---

## 6. Permission policy and security (`SEC`)

| ID | Case | Steps | Expected | P | Coverage |
|---|---|---|---|---|---|
| SEC-001 | Observe files at all levels | `decide(level, ObserveFiles)` for four levels. | `Allow` each time. | P0 | `tst_permissionpolicy` |
| SEC-002 | Suggestions at Observe | `decide(Observe, ShowSuggestion)`. | `Deny`. | P0 | `tst_permissionpolicy` |
| SEC-003 | Suggestions above Observe | `decide(Suggest/Approve/Automate, ShowSuggestion)`. | `Allow`. | P0 | `tst_permissionpolicy` |
| SEC-004 | Move denied at low levels | Move at Observe and Suggest. | `Deny`. | P0 | `tst_permissionpolicy` |
| SEC-005 | Move asks at Approve | `decide(Approve, MoveFile, true)`. | `Ask` (never `Allow`). | P0 | `tst_permissionpolicy` |
| SEC-006 | Move at Automate, no grant | `decide(Automate, MoveFile, false)`. | `Ask`. | P0 | `tst_permissionpolicy` |
| SEC-007 | Move at Automate, granted | `decide(Automate, MoveFile, true)`. | `Allow`. | P0 | `tst_permissionpolicy` |
| SEC-008 | Delete at low levels | Delete at Observe and Suggest. | `Deny`. | P0 | `tst_permissionpolicy` |
| SEC-009 | Delete at high levels | Delete at Approve and Automate. | `Ask` at both; never `Allow`. | P0 | `tst_permissionpolicy` |
| SEC-010 | Run program always denied | All four levels with `RunProgram`. | `Deny`. | P0 | `tst_permissionpolicy` |
| SEC-011 | Change system setting denied | All four levels with `ChangeSystemSetting`. | `Deny`. | P0 | `tst_permissionpolicy` |
| SEC-012 | Unknown action | Cast an invalid action into `decide()`. | `Deny`. | P0 | `tst_permissionpolicy` |
| SEC-013 | Unknown level fallback | Cast an invalid level with a normally allowed action. | Behaves as Observe. | P0 | `tst_permissionpolicy` |
| SEC-014 | Level strings | `toString` for four levels. | `observe`, `suggest`, `approve`, `automate`; `levelNames()` in the same order. | P0 | `tst_permissionpolicy` |
| SEC-015 | Level parsing | `fromString` on exact and wrong-case strings. | Exact succeeds; wrong case/invalid sets `ok = false`, returns Observe. | P0 | `tst_permissionpolicy` |
| SEC-016 | Action names | Round trip all actions; test invalid name. | Exact stable names; invalid name gives empty string / `ok = false`. | P1 | `tst_permissionpolicy` |
| SEC-017 | Default level | Fresh DB or null DB load. | `Observe`. | P0 | `tst_permissionpolicy` |
| SEC-018 | Save and reload level | Save `automate`, reload. | `Automate` read back; stored under `permission_level`. | P0 | `tst_permissionpolicy` |
| SEC-019 | Invalid stored level | Hand-write `permission_level = "boss"`. | Loads as Observe. | P1 | `tst_permissionpolicy` |
| SEC-020 | Invalid charm from UI | `setCharm("Boss")`. | Returns `false`; charm unchanged; no signal. | P0 | `tst_backend`, Manual |
| SEC-021 | Collar change notification | `setCharm("approve")`. | `charmChanged` emitted once; UI label updates. | P1 | `tst_backend`, Manual |
| SEC-022 | Sensitive settings redacted | Write handoff with `api_token` set. | Handoff shows `(redacted)`. | P0 | `tst_handoff` |
| SEC-023 | No secrets in source | Scan tracked files for tokens/passwords. | None in source or docs. | P1 | Manual |
| SEC-024 | Privacy defaults | Fresh install. | `keep_local`, `never_read_contents`, `speech_bubbles`, `learn_from_moves`, `always_ask` all `true`; `sounds = false`. | P0 | `tst_uisettings`, Manual |

---

## 7. Backend / QML integration (`UI`)

| ID | Case | Steps | Expected | P | Coverage |
|---|---|---|---|---|---|
| UI-001 | Fresh empty states | Start with `TEST-DB` and no folders. | Patterns, activity, ledger, to-tidy, duplicates, loose files, gaps are empty; no crash. | P0 | `tst_backend`, Manual |
| UI-002 | View model shapes | Feed records through `views::*`. | Keys match `docs/UI_INTEGRATION.md`: `{id,from,to,count,confidence,confirmed}`, `{id,time,text,kind,undone,canUndo}`, etc. | P0 | `tst_viewmodels` |
| UI-003 | Activity kinds | Mix Completed, Undone and Rejected actions. | `kind` is `tidy`, `skip` or `alert`; `canUndo` true only for completed moves. | P1 | `tst_viewmodels` |
| UI-004 | Recent actions limit | Supply ten actions. | `recentActions()` returns at most three, newest first, kind `done` or `skip`. | P1 | `tst_viewmodels` |
| UI-005 | Ledger grouping | Actions across two local days. | Groups newest day first; `date` is `yyyy-MM-dd`; items have `id`, `time`, `text`, `undone`, `canUndo`. | P0 | `tst_viewmodels` |
| UI-006 | Short time labels | Same day, previous day, older date. | `"09:14"`, `"Yesterday 17:40"`, `"3 Nov 17:40"` style. | P1 | `tst_viewmodels` |
| UI-007 | Day labels | Today, yesterday, older weekday. | `"Today"`, `"Yesterday"`, `"Monday 3 Nov"` style. | P1 | `tst_viewmodels` |
| UI-008 | Watched folder model | Add two folders. | Rows `{path, note}`; paths canonical. | P1 | `tst_viewmodels`, Manual |
| UI-009 | Settings defaults in UI | Open Settings with fresh DB. | All toggles/sliders match `UiSettings::defaults()`; sheep name `Shepard`. | P0 | `tst_uisettings`, Manual |
| UI-010 | Sheep name validation | Set 41 characters, then trimmed 40. | First rejected; second stored. | P1 | `tst_uisettings` |
| UI-011 | Level setting range | Set `-1`, `3`, then `1`. | Out-of-range rejected; `1` stored. | P1 | `tst_uisettings` |
| UI-012 | Bool setting type | Send a string instead of a bool. | Rejected; stored value unchanged. | P1 | `tst_uisettings` |
| UI-013 | Unknown setting key | `setSetting("nope", 1)`. | Returns `false`; no new DB row. | P0 | `tst_uisettings`, `tst_backend` |
| UI-014 | Watched folders validation in UI | Add empty string and duplicate path. | Both rejected; valid paths still stored. | P1 | `tst_uisettings` |
| UI-015 | Memory change signal | Tidy or confirm a pattern. | `memoryChanged` emitted; learned-pattern list refreshed. | P0 | `tst_backend` |
| UI-016 | File change signal | Finish a scan. | `filesChanged` emitted; `scanning` false. | P0 | `tst_backend` |
| UI-017 | Settings change signal | Change a setting. | `settingsChanged` emitted; UI updates. | P1 | `tst_backend` |
| UI-018 | Import state machine | Check, approve, cancel a rules file. | `pendingImport.state` moves through `none`, `checking`, `ready`/`rejected`; `importChanged` emitted. | P0 | `tst_backend`, Manual |
| UI-019 | Learning message | Run search, import and handoff. | `learningMessage` describes last result; visible on Intelligence page. | P1 | `tst_backend`, Manual |
| UI-020 | Speech bubble kinds | Trigger info, happy, curious and concerned notes. | `petSay(text, kind)` with one of those kinds; UI shows a bubble. | P1 | `tst_backend`, Manual |
| UI-021 | Speech bubbles off | Set `speech_bubbles = false`, trigger a note. | No `petSay` signal; no bubble. | P1 | `tst_backend`, Manual |
| UI-022 | Task completion signal | Call `notifyTaskCompleted("done")`. | `taskFinished("done")` emitted once. | P1 | `tst_backend` |
| UI-023 | Null database backend | Construct `Backend(nullptr)`. | Defaults shown; actions do not crash. | P0 | `tst_backend` |
| UI-024 | Refresh | Change DB rows directly, then `refresh()`. | Models re-read and match DB. | P1 | `tst_backend` |
| UI-025 | Security page empty state | Open Security page on current build. | Empty list; no flagged items or crash. | P0 | Manual |
| UI-026 | System page empty state | Open System page. | "Not checked yet"; `healthScore = -1`; storage map empty. | P0 | Manual |
| UI-027 | Suggestions/activity placeholders | Open Intelligence/Ledger on fresh DB. | `suggestions`, `noticed`, `activitySummary` empty; no fabricated data. | P1 | Manual |
| UI-028 | QML models check | Run `tools/models_check.py`. | Empty states and populated states match the fake backend; no binding errors. | P0 | `models_check.py` |
| UI-029 | QML charm/motion/dance checks | Run the corresponding PySide6 scripts. | All pass with the stand-in backend. | P1 | `charm_check.py`, `motion_check.py`, `dance_check.py` |
| UI-030 | Static QML lint | Run `qmllint` on `src/ui/**/*.qml`. | Zero issues. | P0 | Manual |
| UI-031 | Search from UI | Search a known folder word on Intelligence page. | Hits appear with kind and time; empty query shows no false hits. | P1 | Manual |
| UI-032 | Handoff from UI | Click "Write handoff" (or call `writeHandoff()`). | Non-empty path returned; file written next to DB. | P1 | Manual |
| UI-033 | Restart persistence | Change settings, collar, folders, learn a pattern, restart app. | All state restored from the same DB. | P0 | Manual |

---

## 8. Desktop companion and music (`PET`)

| ID | Case | Steps | Expected | P | Coverage |
|---|---|---|---|---|---|
| PET-001 | Initial appearance | Launch the portable app. | Transparent sheep visible; no console window; no install prompt. | P0 | Manual |
| PET-002 | Idle animation | Leave the sheep alone. | Idle pose/breathing continues without high CPU. | P1 | Manual |
| PET-003 | Wander toggle | Turn `wander` off. | Sheep stops walking; turning it on resumes. | P1 | Manual |
| PET-004 | Sleep when idle | Leave idle with `sleep_when_idle = true`. | Sheep sleeps; toggling off prevents it. | P2 | Manual |
| PET-005 | Click reactions | Click the sheep with `react_to_clicks` on/off. | Reaction shown only when enabled. | P1 | Manual |
| PET-006 | Sit when panel opens | Open Shepard with the setting on. | Sheep sits; off keeps its previous pose. | P2 | Manual |
| PET-007 | Fullscreen step aside | Start a fullscreen app with `step_aside_fullscreen = true`. | Sheep moves aside; returns afterwards. | P1 | Manual |
| PET-008 | Calm motion | Enable `calm_motion`. | Movement amplitude/frequency reduced; no errors. | P2 | Manual |
| PET-009 | Animation frequency level | Move slider through 0, 1, 2. | Three distinct speeds; all persist after restart. | P2 | Manual |
| PET-010 | Blinking | Watch the sheep with `blinking` on/off. | Blinks only when enabled. | P2 | Manual |
| PET-011 | Drag and drop position | Drag the sheep, restart. | Position is not required to persist by spec; drag itself is smooth and stays on screen. | P2 | Manual |
| PET-012 | Quiet hours | Enable `quiet_hours`, trigger a speech note at night. | Bubble suppressed or softened according to current UI behaviour. | P1 | Manual |
| PET-013 | Sounds default | Fresh install with `sounds = false`. | No audio played. | P1 | Manual |
| PET-014 | Beat analyzer unit test | Run `ctest -R audio_analyzer`. | Test passes on Windows. | P0 | `audio_analyzer` |
| PET-015 | Synthetic music dance | Play a generated track with the music bridge. | Sheep dances on detected beats. | P1 | `dance_check.py`, Manual |
| PET-016 | Live music loopback | Play system audio with the helper running. | Beats detected; no crash when no device is present. | P1 | `live_music_check.py`, Manual |
| PET-017 | Helper missing | Remove/rename the audio helper. | App still starts; dancing unavailable; no modal error. | P2 | Manual |

---

## 9. Handoff (`HAN`)

| ID | Case | Steps | Expected | P | Coverage |
|---|---|---|---|---|---|
| HAN-001 | Basic handoff | Build handoff from a DB with patterns and gaps. | Markdown with headings for learned patterns, gaps and settings. | P0 | `tst_handoff` |
| HAN-002 | Empty handoff | Build from a fresh DB. | Valid short Markdown; no fabricated rows. | P1 | `tst_handoff` |
| HAN-003 | Secret redaction | Add settings with `api_key`, `token`, `password`, `secret`. | Values shown as `(redacted)`. | P0 | `tst_handoff` |
| HAN-004 | Home shortening | Use a path under the given home folder. | Written as `~`. | P1 | `tst_handoff` |
| HAN-005 | No file contents | Create a pattern/gap for a file with unique content. | Unique content never appears in handoff. | P0 | `tst_handoff` |
| HAN-006 | Write path | Call `writeHandoff()` on the portable app. | Returns path next to DB; `kiro-handoff.md` exists and is readable. | P1 | Manual |
| HAN-007 | Write failure | Point DB at an unwritable folder. | Returns empty string; no crash. | P1 | Manual |
| HAN-008 | Deterministic time | Pass a fixed `now`. | Header contains that time; two runs match. | P1 | `tst_handoff` |
| HAN-009 | Level in handoff | Build with `automate` and with `observe`. | Current collar level is stated. | P2 | `tst_handoff` |
| HAN-010 | Unicode paths | Use a folder name with non-ASCII characters. | Text stays valid UTF-8; no replacement noise. | P2 | `tst_handoff` |
| HAN-011 | JSON handoff | Build JSON from a DB with a pattern, gap and correction. | Same facts as the Markdown; ormat_version 1. | P0 | `tst_handoffdocs` |

| HAN-012 | Documents cover the data | List every JSON field, setting key, level, verdict and gap kind. | Each is named in GUIDE.md or GLOSSARY.md. | P0 | `tst_handoffdocs` |

| HAN-013 | Write the folder | Write the bundle twice into a new folder. | Five files; second run replaces them and leaves other files. | P1 | `tst_handoffdocs` |
| KIR-001 | Blocked by privacy setting | Press Ask Kiro with "Keep everything on this machine" on. | Refused with the reason; Kiro is never started. | P0 | `tst_backend` |
| KIR-002 | Kiro not installed | Press Ask Kiro with no `kiro-cli`. | Install steps with the PowerShell line and the download page. | P0 | `tst_kirorunner`, `tst_backend`, `kiro_check.py` |
| KIR-003 | Headless, no tools | Start a run. | Arguments are `chat --v3 --no-interactive`; no trust flag; prompt on stdin. | P0 | `tst_kirorunner` |
| KIR-004 | Rules need approval | Kiro answers with rules. | Rules are checked and practised; nothing is learned or moved until Approve. | P0 | `tst_backend` |
| KIR-005 | Bad answers | Signed-out, failed, empty, cut-off, bad JSON, unsafe rules, slow. | A plain message each; nothing learned; slow runs are stopped. | P0 | `tst_kirorunner`, `tst_backend` |
| KIR-006 | Plain-text display | Kiro replies with HTML. | Shown as typed, never as markup. | P0 | `kiro_check.py` |

---

## 10. Build, package, performance, recovery (`REL`)

| ID | Case | Steps | Expected | P | Coverage |
|---|---|---|---|---|---|
| REL-001 | Clean test run | Configure/build preset `windows`, run all ctest suites. | 14 suites pass (13 Qt Test + audio). | P0 | `tools/run_tests.ps1` |
| REL-002 | Test log and lock | Run the script twice concurrently. | Only one run proceeds; `build/cmake/last-test-run.log` contains results. | P2 | Manual |
| REL-003 | Save hook | Save a `.cpp` under `src/` with the Kiro hook installed. | Test script runs automatically. | P2 | Manual |
| REL-004 | Release package | Run `package_windows.ps1`. | `build/cmake/package/eSheepShepard/` and zip created with the executable, QML imports and Qt plugins. | P0 | Manual |
| REL-005 | Package dependency check | Run `check_package.ps1`. | No missing DLLs, no debug Qt DLLs. | P0 | Manual |
| REL-006 | Clean-PATH smoke | Let the script run the audio helper and `tst_database` without Qt/MinGW on PATH. | Both work from the package. | P0 | Manual |
| REL-007 | SQLite plugin from package | Run the database smoke test from the package. | `qsqlite.dll` loads from the package folder. | P0 | Manual |
| REL-008 | GUI on clean machine | Copy the unzipped package to a machine without Qt. | App starts and shows the sheep and windows; record any failure. | P1 | Manual |
| REL-009 | Large scan timing | Scan a folder with 20,000 small files. | Completes with `maxFiles` respected; UI never freezes; record elapsed time. | P1 | Manual |
| REL-010 | Repeated scans | Trigger 20 rescans. | No runaway threads or memory growth; final results correct. | P1 | Manual |
| REL-011 | Database under load | Scan and learn while writing settings. | No "database is locked" errors within the busy timeout. | P1 | Manual |
| REL-012 | Kill during move | Terminate the app mid-move, restart. | No file loss; action record is consistent; undo offered only for valid completed moves. | P1 | Manual |
| REL-013 | Clock change | Change system clock, add an event, restore clock. | UTC storage and local-time display remain consistent. | P2 | Manual |
| REL-014 | Low disk space | Simulate a full volume during a move. | Error surfaced; no partial overwrite; no crash. | P2 | Manual |
| REL-015 | Licence files | Inspect the package. | `LICENSE` present; Qt LGPL and MinGW runtime notes included. | P1 | Manual |

---

## 11. Not built / future cases (`FUT`)

These describe the intended roadmap. **Run only the "Today" expectation on the
current build.** The "Future" expectation becomes testable once the stub is
implemented; keep these cases in the backlog.

| ID | Intended case | Today | Future expectation | P | Coverage |
|---|---|---|---|---|---|
| FUT-001 | Security page shows flagged items | Empty list, no crash | Suspicious downloads/extensions listed with plain-language warnings. | P1 | `Future` |
| FUT-002 | Security alert for executable download | No detector exists | Alert appears with source folder and reason; no auto-delete. | P1 | `Future` |
| FUT-003 | Security check requires permission | No check to gate | Read/alert follows `PermissionPolicy` levels. | P0 | `Future` |
| FUT-004 | System health score | `healthScore = -1`, "not checked yet" | Score computed and shown with reasons. | P1 | `Future` |
| FUT-005 | Storage breakdown | Empty `storageBreakdown`, `storage` map empty | Free/used text and categories shown; no file contents. | P1 | `Future` |
| FUT-006 | Startup app suggestions | Empty `statusRows`/`suggestions` | Startup entries listed; changes require approval. | P1 | `Future` |
| FUT-007 | Health notes | Empty `healthNotes` | Notes explain detected maintenance issues. | P2 | `Future` |
| FUT-008 | Live filesystem watcher: new file | New file found only after rescan | New file appears promptly without manual rescan. | P0 | `Future` |
| FUT-009 | Live watcher: rename | Old/new seen only after rescan | Rename reflected without duplicate stale entries. | P1 | `Future` |
| FUT-010 | Live watcher: delete | Stale until rescan | Entry removed promptly; history preserved. | P1 | `Future` |
| FUT-011 | Live watcher: folder removed | Error on next scan | Watch disabled with a clear notice; no crash. | P1 | `Future` |
| FUT-012 | Live watcher: permission revoked | Watch list unchanged | Watching stops for that folder immediately. | P0 | `Future` |
| FUT-013 | Watch only permitted folders | Scanner enforces roots today | Watcher also enforces roots and ignores links. | P0 | `Future` |
| FUT-014 | No excessive polling | Manual idle check today | Event-driven watching with measured low CPU/disk. | P1 | `Future` |
| FUT-015 | Learn from Explorer moves | No learning (documented) | Pattern learned from external move if permitted. | P0 | `Future` |
| FUT-016 | PatternLearner module | Empty stub | Holds the learning logic currently in `FileWorker`. | P2 | `Future` |
| FUT-017 | Background service | Empty stub | Service runs without a visible window and shuts down cleanly. | P1 | `Future` |
| FUT-018 | Sheep controllers | Empty stubs | Controllers own behaviour now in QML. | P2 | `Future` |
| FUT-019 | Browser extension consent | No integration | Explicit opt-in, minimal data, documented handling. | P2 | `Future` |
| FUT-020 | Cloud integration opt-in | Not present, all local | Optional and clearly disclosed; core works offline. | P2 | `Future` |
| FUT-021 | Installer and auto-start | Portable folder only | Installer/uninstaller and opt-in auto-start. | P2 | `Future` |
| FUT-022 | Cross-platform build | Windows only | macOS/Linux builds honour the same permission and privacy rules. | P2 | `Future` |

---

## 12. Traceability summary

| Automated suite | Covers |
|---|---|
| `tst_learning` | INT-001 to INT-022, INT-049 to INT-052, MEM-040, MEM-041 |
| `tst_ruleimport` | INT-035 to INT-046 |
| `tst_backend` | INT-023 to INT-034, FSM-025 to FSM-038, UI-015 to UI-024, MEM-046 |
| `tst_database` | MEM-001 to MEM-013, MEM-039 |
| `tst_memory_tables` | MEM-014 to MEM-038 |
| `tst_migrations` | MEM-007 to MEM-010 |
| `tst_filescanner` | FSM-002 to FSM-024 |
| `tst_duplicatedetector` | FSM-026 to FSM-028 |
| `tst_fileorganizer` | FORG-001 to FORG-027 |
| `tst_permissionpolicy` | SEC-001 to SEC-019 |
| `tst_uisettings` | UI-009 to UI-014, SEC-024 |
| `tst_viewmodels` | UI-002 to UI-008 |
| `tst_handoff` | HAN-001 to HAN-005, HAN-008, HAN-009 |
| `audio_analyzer` | PET-014 |
| PySide6 checks | UI-028, UI-029, PET-015, PET-016 |
| Manual only | FSM-030 to FSM-046, UI-025 to UI-033, PET-001 to PET-013, REL-004 to REL-015, all `FUT` "Today" rows |

### Gaps in automation worth adding next

1. Convert FSM-030 to FSM-046 into a backend-driven rescan test with a temp
   folder and simulated create/rename/delete.
2. Add a regression test asserting that no `QFileSystemWatcher` is active and
   that Explorer moves do not create patterns.
3. Add explicit tests for empty states of `flaggedItems`, `statusRows`,
   `storageBreakdown`, `healthNotes`, `suggestions`, `noticed` and
   `activitySummary` so future monitors cannot silently break the UI.
