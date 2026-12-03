# Phase 9: UI and learning upgrades — Requirements

No git. Install nothing. Do not launch the GUI. Build only in `build/cmake`.
Workstreams are done in order, each built and tested before the next.
Drag and drop is deferred and not built.

## W1 Handoff viewer
- Intelligence shows a read-only, plain-text preview of `Backend::handoffText()`
  (`TextEdit` with `textFormat: PlainText`, `readOnly`). Nothing in it is run,
  followed or rendered as rich text or links.
- "Write Kiro handoff" stays; "Open file" opens the path `writeHandoff()`
  returned (`Qt.openUrlExternally` on a `file:` URL), shown only once written.
- Tests: sample text appears; empty state when there is no text.

## W2 Edit pattern rules
- `Database::updatePatternRule(id, fileType, destinationFolder)` changes only
  those two columns; accepts, total, occurrences and confirmed are kept. It
  fails if another pattern already has that type, source and destination.
- File type: trim, lower case, strip one leading dot, 1–20 letters or digits.
- Destination: an existing folder inside a watched folder, never in the
  review folder (the same check as "Put it in…").
- Safety: an edited rule loses any automation grant (`MoveFile` on
  `pattern:<id>` is revoked), so it must be approved again (Tidy or
  "Let it act") before it can act alone. `PermissionPolicy` is unchanged.
- `Backend::setPatternRule(id, fileType, folder)`: validates, saves,
  refreshes, rescans; returns false with `learningMessage` set on failure.
- UI: "Edit" on each pattern in Shepard (Intelligence) and the Notebook
  (Learned): a type field, a folder picker, Save and Cancel.
- Tests: valid edit, outside watched folders, review folder, missing folder,
  type normalisation, grant revoked after edit, UI Save calls the backend.

## W3 Expandable cards
- `components/ExpandableCard.qml`: title, subtitle, chevron, content; opens
  with a height animation (instant while `calm_motion` is on); toggles by
  click and by Space/Enter when focused; `Accessible.name` is the title.
- Used for: each Ready-to-tidy group (all files, destination, score, pattern
  id), Loose files and the gap log (no 8-item limit; gaps grouped by kind),
  each pattern, the System and Security detail rows, and Activity and Ledger
  entries (full text shown when expanded).
- Registered in `components/qmldir` and the root `CMakeLists.txt`.
- Tests: headers toggle; items past the eighth are shown only when expanded.

## W4 Learning map
- `src/intelligence/LearningGraph.{h,cpp}` builds nodes and edges from
  patterns, `correction` events and gaps. Node kinds: `folder`, `type`,
  `gap`, `correction`; IDs are stable (`folder:<path>`, `type:<ext>`,
  `gap:<id>`, `correction:<type>|<source>|<destination>`).
- Deterministic layout with x and y in 0..1; at most 60 nodes and 120 edges
  (strongest patterns kept first). Labels are a folder name or a type; full
  paths only in `detail`. No file contents.
- `Backend.learningGraph` (`{nodes, edges, truncated}`), rebuilt in
  `refresh()` and signalled with `memoryChanged`.
- `components/LearningMap.qml` in an expandable card at the top of
  Intelligence: paper style, ink edges, dashed rose edges for gaps and
  corrections, pan (drag), zoom (wheel, buttons), hover highlight, click for
  details with Edit and Forget, kind filters, empty state.
- Tests: `tst_learninggraph.cpp`, a backend refresh test, `tools/graph_check.py`.

## Finish
- All tests (`windows` presets, `--timeout 60`), qmllint, QML checks,
  Release package and `check_package.ps1`; docs updated with facts.
