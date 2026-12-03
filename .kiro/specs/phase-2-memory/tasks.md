# Phase 2: Memory — Tasks

No git commands. Build only in `build/cmake`.

- [x] 1. Add action names to `PermissionPolicy` (`actionName`, `actionFromName`)
      and test them. _R4.2_
- [x] 2. Replace `createSchema` with numbered migration steps; set
      `schemaVersion` to 2. _R2_
- [x] 3. Add the five tables and their `Database` methods. _R1, R3, R4_
- [x] 4. Update the Phase 1 table-list test to the seven Phase 2 tables. _R5.5_
- [x] 5. Write `tests/memory/tst_memory_tables.cpp` (CRUD for each table, undo)
      and `tests/memory/tst_migrations.cpp`; register both with `ctest`. _R5.1–R5.3_
- [x] 6. Clean build in `build/cmake`; run all tests. _R5.4_
- [x] 7. Add up to 8 factual lines to `docs/KIRO_WRITEUP.md`.
