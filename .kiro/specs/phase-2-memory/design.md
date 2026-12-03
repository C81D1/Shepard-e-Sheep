# Phase 2: Memory — Design

## Schema (version 2)

Times are stored as UTC Unix seconds (`INTEGER`).

| Table | Columns | Notes |
|---|---|---|
| `preferences` | `id`, `category`, `key`, `value`, `confidence REAL 0..1`, `updated_at` | `UNIQUE(category, key)`; writes replace the existing row |
| `behaviour_events` | `id`, `occurred_at`, `kind`, `file_type`, `source_folder`, `destination_folder`, `detail` | Append-only. Indexed on `occurred_at` |
| `file_patterns` | `id`, `file_type`, `source_folder`, `destination_folder`, `occurrences`, `confidence REAL 0..1`, `confirmed 0/1`, `last_seen` | `UNIQUE(file_type, source_folder, destination_folder)`; recording an existing pattern adds 1 to `occurrences` |
| `action_history` | `id`, `created_at`, `kind`, `status`, `summary`, `source_path`, `destination_path`, `completed_at`, `undone_at` | `status` is one of `proposed`, `completed`, `undone`, `failed`, `rejected` (enforced by `CHECK`). Indexed on `created_at` |
| `permissions` | `id`, `action`, `scope`, `granted_at`, `revoked_at` | `UNIQUE(action, scope)`; a non-null `revoked_at` means revoked |

`CHECK` constraints also keep `confidence` in 0..1 and `occurrences` at least 1.

## Migrations

- **Steps:** a fixed list of steps in `Database.cpp`, each one a set of
  `CREATE` statements. Step 1 is the Phase 1 schema, and step 2 adds the five
  tables and their indexes.
- **On open:**
  - Read the stored version. A database with no tables at all counts as
    version 0.
  - If the stored version is newer than this build supports, fail and change
    nothing.
  - Otherwise apply each missing step in its own transaction, together with
    the new version number. If a step fails, roll it back and fail.
- **`Database::schemaVersion`** becomes `2`.

## Undo data for moves

- `recordMove(summary, source, destination, status)` stores the original path
  and the new path in `action_history`.
- `undoMove(id)` returns the reverse move (from the destination back to the
  source), but only for a completed move.
- `markUndone(id)` changes the status from `completed` to `undone` and records
  the time. It uses a single `UPDATE ... WHERE status = 'completed'`, so a
  second call does nothing and returns false.
- This phase stores the data needed to undo a move. It does not touch any
  files.

## Permissions table and the policy

- **Action names:** `PermissionPolicy` gains `actionName(Action)` and
  `actionFromName(QString)`, so the six actions are still listed in one place.
  The permissions table stores those names.
- **Lookups:** `isAuthorised(action, scope)` reads the table. A caller then
  passes the result to `decide(level, action, authorisedBefore)`. `decide`
  itself does not change, so a stored grant can never make deleting files
  `Allow`.

## Errors

Every write returns `bool`, or `qint64` with `-1` meaning failure, and sets
`lastError()`. Reads return an empty value or an empty list when the database
is closed or the row is missing.
