# Phase 2: Memory — Requirements

Extends `src/memory/Database` with the five remaining tables from
`docs/ARCHITECTURE.md` §5 (line 169), adds schema migrations, and records the
data needed to undo a file move. Storage only: nothing in this phase scans,
moves or learns.

## Out of scope

- Moving files, learning patterns, or wiring the tables to the UI or `Backend`.
- Encrypting the database.

## Requirements

### R1. Tables
1. The schema SHALL have seven tables:
   - kept from Phase 1: `schema_version` and `settings`;
   - new: `preferences`, `behaviour_events`, `file_patterns`,
     `action_history` and `permissions`.
2. Each new table SHALL have create, read and delete operations in
   `Database`. `preferences`, `file_patterns`, `action_history` and
   `permissions` SHALL also have update.
3. `behaviour_events` SHALL be append-only: events are never edited, only
   removed.
4. Every query that takes a value SHALL use bound parameters.
5. In line with `SECURITY.md` §6, no table SHALL store file contents.
   Events and patterns store file types and folders, not document text.
6. Preferences, events and patterns SHALL each be clearable in one call, so
   learning can be reset.

### R2. Migrations
1. The single row in `schema_version` SHALL record the schema version, now `2`.
2. Opening a database at an older version SHALL apply each missing step in
   order.
3. Each step SHALL run in its own transaction. A failed step SHALL leave the
   database at the previous version.
4. A version-1 database from Phase 1 SHALL upgrade to version 2 with its
   settings intact.
5. Opening a database newer than this build understands SHALL fail cleanly,
   with a clear error and nothing changed.
6. Reopening a current database SHALL change nothing.

### R3. Undo data for moves
1. A move SHALL be recorded in `action_history` with its original path and
   the path it was moved to.
2. The reverse move SHALL be available only for a move whose status is
   `completed`.
3. Marking a move as undone SHALL be allowed once, and only from `completed`.
   The record SHALL be kept, with status `undone` and a time.
4. A move with an empty original or destination path SHALL be rejected.

### R4. Approved capabilities
1. `permissions` SHALL record which actions the user has authorised, and for
   what scope.
2. Actions SHALL be stored by the names defined in `PermissionPolicy`, which
   stays the only place the actions are listed.
3. A permission SHALL be revocable. A revoked permission SHALL no longer count
   as authorised, and granting it again SHALL restore it.
4. Storing a permission SHALL not change what `PermissionPolicy::decide`
   returns. For example, deleting files still always needs approval.

### R5. Tests and build
1. Each new table SHALL have create, read, update (where it applies) and delete
   tests.
2. Migrations SHALL be tested for:
   - a fresh database;
   - an upgrade from version 1;
   - reopening a current database;
   - refusing a newer database.
3. Undo SHALL be tested for:
   - the reverse move;
   - refusing to undo a proposed move;
   - refusing to undo twice;
   - rejecting empty paths.
4. All tests SHALL pass under `ctest --preset windows` in a clean
   `build/cmake`.
5. The Phase 1 test that asserts exactly two tables SHALL be updated to the
   Phase 2 table list, because R1.1 replaces that requirement.
