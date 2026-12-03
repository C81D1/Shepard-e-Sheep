# Phase 4: Files — Requirements

Build `FileScanner`, a hash-based `DuplicateDetector` and `FileOrganizer`,
following the filesystem safety checks in `docs/SECURITY.md` §4 (line 56). Run
them off the GUI thread, only in permitted folders, and only where
`PermissionPolicy` allows. Show the real results in the UI.

## Decisions

- **Permitted folders** are the Notebook's watched folders. "Add a folder" now
  opens a folder picker. Drive roots, the Windows folder and the Program Files
  folders are refused.
- **The duplicate check respects "Never read file contents".** Hashing reads
  every byte of a file, and that setting is on by default. While it is on, no
  file is hashed and the Files page explains why.
- **Hashes are never stored.** File bytes go through SHA-256 and are discarded.
  Only names, types, sizes and folders are used for organising.
- **Undo follows the policy.** Undo is itself a move, so it needs the
  `approve` or `automate` level and the user's click, like any other move.
- **Moves stay on one drive.** A move is a rename on the same volume. Moving
  across drives would mean copying and then deleting the original, so it is
  refused.
- **Ready to tidy comes from learned patterns.** A file is suggested when a
  learned pattern matches its type and folder, and the pattern's destination
  is permitted.

## Requirements

### R1. Scanning
1. The scanner SHALL list regular files in permitted folders, up to a depth of
   8 and at most 20,000 files.
2. It SHALL never follow or list symbolic links, junctions or `.lnk`
   shortcuts, whether files or folders.
3. It SHALL skip hidden files and folders, and the review folder.
4. It SHALL reject any path that resolves outside the permitted folders.
5. It SHALL read only metadata (name, type, size, modified time).

### R2. Duplicates
1. Files SHALL be grouped by size first. Only same-size files with more than
   0 bytes SHALL be hashed with SHA-256, streamed in chunks.
2. A group SHALL contain only files with the same hash. The oldest file SHALL
   be the one kept.
3. Unreadable or locked files SHALL be skipped and reported, not treated as
   duplicates.
4. While "Never read file contents" is on, no file SHALL be hashed.

### R3. Moving (`SECURITY.md` §4, in order)
1. **Validate the source:** it must exist, be a regular file and not a link,
   and be inside a permitted folder.
2. **Validate the destination:** it must be inside a permitted folder, not a
   link, and on the same volume as the source.
3. **Check the policy:** `PermissionPolicy::decide(level, MoveFile,
   authorisedBefore)`. `Deny` refuses the move. `Ask` refuses it unless the
   user approved it.
4. **Check for conflicts:** an existing file SHALL never be overwritten. A free
   name is used instead, for example `report (2).pdf`.
5. **Confirm it can be done safely:** the move SHALL be a rename that fails
   rather than replaces. A failure (such as a locked file) SHALL leave the file
   untouched.
6. **Record it:** the move is stored as `proposed` before it happens, then
   marked `completed` or `failed`.
7. No user file SHALL ever be deleted or overwritten.

### R4. Duplicates to review, and undo
1. Setting duplicates aside SHALL move every copy except the kept one to
   `<watched folder>/eSheep Review/`, with all of R3 applying.
2. Undo SHALL move a completed move back, if nothing is now at the original
   path. Otherwise it SHALL refuse. It SHALL never overwrite.
3. A successful undo SHALL mark the record `undone`. A move SHALL be undoable
   once.

### R5. Off the GUI thread
1. Scanning, hashing, moving and undoing SHALL run on a worker thread with its
   own database connection.
2. The UI SHALL show when a scan is in progress, and the result or error of
   the last action.

### R6. UI
1. Files → Ready to tidy and Duplicates SHALL show the real results, with the
   §5.1 keys.
2. "Tidy" SHALL move a group, "Set aside" SHALL move the extra copies of a
   duplicate to review, and "Keep both" SHALL hide that duplicate for the
   session.
3. Undo SHALL be enabled for completed moves in Activity and the Ledger.

### R7. Tests
1. Unit tests SHALL cover:
   - scanning inside and outside permitted folders;
   - symlinks, junctions and shortcuts;
   - duplicate detection;
   - every R3 check, including conflicts, locked files and policy refusals;
   - moving to review;
   - undo, including undo conflicts.
2. All tests SHALL pass in a clean `build/cmake`. The QML checks SHALL cover
   the new buttons.
