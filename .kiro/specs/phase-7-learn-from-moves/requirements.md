# Phase 7: Learning from your own moves — Requirements

The missing learning step: patterns come from moves the user makes, not only
from imported rules. No git. Build only in `build/cmake`. Install nothing.

## R1 Loose files
- A scan lists "loose files": files with an extension, directly inside a
  watched folder, whose file type and folder no learned pattern covers (the same rule as the
  `no_rule` gap). At most 50. Keys: `path`, `name`, `type`, `folder`
  (label), `folderPath`.
- The Files page shows them in a "Loose files" card with a "Put it in…"
  button that opens a folder picker starting in the file's folder.

## R2 The move
- `Backend.moveLooseFile(index, folder)` accepts a path or `file:` URL. It
  refuses a folder that is not inside a watched folder, is not an existing
  folder, or is (or is inside) the review folder, and says why.
- The move runs on the worker through `FileOrganizer::move` with all its
  checks and the current permission level; at Observe or Suggest it is
  refused and nothing is learned.

## R3 Learning
- After a successful move, and only while the "learn from moves" setting is
  on (default on), the worker records the pattern (file type, source folder,
  destination folder, canonical paths), records the move as one accepted
  verdict, and links the move to the pattern (`action_history.pattern_id`,
  through the new `Database::setActionPattern`).
- The user's own move counts as an accept, so a new pattern scores
  (1+1)/(1+2) = 0.67 and the DecisionEngine says "ask". Without it the score
  would be 0.5 and nothing would ever be suggested.
- A file without an extension is moved but not learned from.

## R4 Then
- The next scan shows matching files in "Ready to tidy" with their score.
- Tidy is one accept (score up); undoing a pattern's move, including the
  first manual move, is one reject (score down). Thresholds and
  `PermissionPolicy` are unchanged.

## R5 Tests and docs
- An end-to-end `tst_backend` test with no pre-inserted pattern: move a loose
  file, see the pattern at 0.67, see the matching file in Ready to tidy, Tidy
  raises the score, undo lowers it; Observe learns nothing; bad destinations
  are refused; the setting off moves without learning.
- `models_check` covers the card, the score text and the call.
- README, `PROJECT_STATUS.md`, `KIRO_WRITEUP.md` updated; package rebuilt
  and checked.
