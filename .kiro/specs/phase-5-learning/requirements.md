# Phase 5: Learning — Requirements

Score learned patterns, decide what to do with them, learn from corrections,
log what the sheep cannot handle, search the notes, write a handoff for Kiro,
and import sorting rules safely. Results reach the pet.

## Decisions

- **An example** is one user verdict on a pattern:
  - An *accept* is a file moved by "Tidy".
  - A *reject* is a correction: "Not there" on a suggestion, or undoing a move
    the pattern made.
  - `total = accepts + rejects`.
- **The score** is `(accepts + 1) / (total + 2)`. A new pattern starts at 0.5.
  The score is stored in `file_patterns.confidence`, so the UI shows it.
- **Acting needs everything at once:**
  - a score of 0.9 or more;
  - 10 or more examples;
  - the Automate level;
  - a grant in `permissions` for `MoveFile` on scope `pattern:<id>`, which
    `Backend.allowAutomation(id)` creates.

  `PermissionPolicy` makes the final call. Deleting, running programs and
  changing system settings are never affected.
- **Auto-moves** use the same `FileOrganizer` checks as manual ones, are
  recorded, and can be undone. Undoing one counts as a correction.
- **Imported rules are data only.** A JSON file with a fixed, closed set of
  keys, parsed with `QJsonDocument`. Nothing is evaluated, run or loaded as
  code. Unknown keys are rejected.
- **An approved import** becomes patterns in every watched folder, with one
  accept (score 0.67), so they start at "ask".
- **The handoff** is written from the database only. It never opens user
  files. Setting values with secret-looking names are redacted, and the home
  folder is shown as `~`.

## Requirements

### R1. PreferenceEngine
1. `score(accepts, total) = (accepts + 1) / (total + 2)`, with inputs clamped
   so that `0 <= accepts <= total`.
2. Recording an outcome SHALL update `accepts` and `total`, store the new
   score in `confidence`, and record a `correction` event when it is a reject.

### R2. DecisionEngine
1. A score below 0.6 SHALL give *observe*: nothing is suggested.
2. A score from 0.6 to below 0.9 SHALL give *ask*: suggest, and wait for
   approval.
3. A score of 0.9 or more with 10 or more examples MAY give *act*, but only if
   `PermissionPolicy::decide(level, MoveFile, authorised)` is `Allow`.
   Otherwise it SHALL give *ask*.
4. *Ask* SHALL fall back to *observe* when the policy denies `ShowSuggestion`
   (the Observe level).

### R3. Corrections and the gap log
1. "Not there" and undoing a pattern's move SHALL record a reject.
2. The gap log SHALL record:
   - files with no rule (`no_rule`);
   - moves the policy blocked (`blocked`);
   - refused moves (`refused`);
   - unreadable files (`unreadable`);
   - rejected imports (`import_rejected`).

   Entries SHALL be grouped by kind and detail, with a count. Details SHALL
   hold types, folders and reasons, never file contents.

### R4. Keyword search
1. Every keyword SHALL match (AND), ignoring case.
2. Search SHALL cover the activity, patterns, preferences and the gap log.
3. `%` and `_` SHALL be matched literally. Values SHALL be bound. At most 50
   results SHALL be returned.

### R5. Kiro handoff
Markdown covering:
- the schema version and the permission level;
- the watched folders, with the home folder redacted;
- each pattern with its score and decision;
- the gap log and recent corrections;
- non-secret settings.

It SHALL contain no file contents and no secret values.

### R6. Rule import
1. **Validate:**
   - at most 256 KB and at most 100 rules, with `version` equal to 1;
   - `extensions` are 1–10 letters or digits;
   - `source` and `destination` are relative paths with no `..`, no drive
     letter and no leading slash;
   - names are at most 80 characters;
   - any other key is rejected.
2. **Practice:** each valid rule runs in a fresh practice folder with sample
   files. The real `FileOrganizer` runs there, and the file must land at the
   destination. No user file is touched.
3. **Preview:** count the real files that would match, without moving
   anything.
4. **Approval:** nothing is saved until the user approves. Cancelling discards
   the import.

### R7. Connected to the pet
`Backend` SHALL emit `petSay(text, kind)` when:
- new suggestions appear;
- the sheep acts on its own;
- a correction is noted;
- an import is ready or approved;
- the handoff is written.

`main.cpp` SHALL connect it to the pet's `say()`. Nothing SHALL be said while
"Speech bubbles" is off.

### R8. Tests
Unit tests for R1–R6, the decisions made in a real worker scan, and the
schema upgrade to version 3. A clean `build/cmake` build SHALL pass, and so
SHALL qmllint and the QML checks.
