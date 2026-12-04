# eSheep — Security and Privacy

## 1. Security Philosophy

eSheep is designed to be a trusted desktop companion.

Because the application can observe permitted computer activity and perform filesystem operations, security and privacy must be fundamental architectural requirements.

The objective is to provide useful automation without compromising user control.

**eSheep should never prioritise convenience over the safety of the user's computer.**

---

## 2. Local-First Architecture

The initial implementation prioritises local processing.

Principles:
- Store behavioural memory locally.
- Avoid unnecessary external API requests.
- Do not transmit personal files to external services.
- Keep user preferences on the local machine.
- Make external integrations optional.
- Clearly disclose any future cloud-based functionality.

Routine file organisation and preference recognition should not require an internet connection.

---

## 3. Permission Management

eSheep should operate using explicit permissions.

### Default Permissions

- No unrestricted filesystem access.
- No automatic deletion of user files.
- No automatic execution of downloaded programs.
- No silent modification of sensitive system settings.
- No unrestricted browser access.

### Permission Levels

| Level | Description |
|---|---|
| Observe | Read permitted information and identify patterns |
| Suggest | Recommend actions without executing them |
| Approve | Request permission before each operation |
| Automate | Perform previously authorised low-risk operations |

Users should be able to inspect and change these permissions.

In the code, the rules live only in `src/security/PermissionPolicy`: unknown
actions are denied, an unreadable level gives Observe, and deleting files,
running programs and changing system settings are never `Allow`. Acting
without asking needs Automate, a per-pattern `MoveFile` grant, and a learned
score of at least 0.9 from 10 or more user verdicts (`DecisionEngine`).

---

## 4. Filesystem Safety

All filesystem operations must follow safety checks.

Before moving or modifying files:

1. Validate the source path.
2. Validate the destination path.
3. Check whether the operation is permitted.
4. Check for filename conflicts.
5. Confirm that the operation can be completed safely.
6. Record the operation in the action history.

### Destructive Operations

File deletion must never occur silently.

Potentially destructive actions should require explicit user approval.

`src/filesystem/FileOrganizer` implements the six steps above. It moves only
inside watched folders, refuses links and cross-drive moves, picks a free name
instead of overwriting, and records a `proposed` action before renaming. It
has no delete operation: duplicates are moved to `<watched folder>/eSheep Review`.

Where possible, operations should support:
- Reversal.
- Recovery.
- Action history.
- Clear explanations of proposed changes.

---

## 5. Security Monitoring

The initial security system is intended to provide basic monitoring, not replace established antivirus software.

Potential detection areas:
- Suspicious file extensions.
- Unexpected executable downloads.
- Files with unusual characteristics.
- Potentially dangerous download locations.
- Suspicious URLs through future browser integration.

Detection results should be presented as warnings rather than definitive malware classifications unless supported by a trusted detection engine.

`src/security/SecurityMonitor` implements the first three, as warnings: a
program named like a document or picture, a name using the right-to-left
character, and a program or script in Downloads or marked by Windows as
downloaded (it reads only the small Zone.Identifier stream, not the file).
It never opens, runs or deletes a file. "Set aside" moves one to the review
folder through `FileOrganizer`, at the current permission level.

### Security Limitations

eSheep should not claim to provide comprehensive antivirus protection in its initial release.

Integration with established security tools may be considered in future versions.

---

## 6. Behavioural Privacy

Behavioural learning introduces additional privacy considerations.

eSheep should only record information necessary for its intended functionality.

Examples of relevant information:
- File categories.
- File destinations.
- Repeated organisation actions.
- User corrections.
- Automation preferences.

Avoid collecting:
- Personal document contents unnecessarily.
- Passwords.
- Authentication tokens.
- Private messages.
- Unrelated application activity.

Users should be able to inspect, reset and disable behavioural learning.

Today the database stores file types, folders, paths and short notes, never
file contents. Files are only read to compare duplicates, and only after the
user turns off "Never read file contents" (on by default). Imported sorting
rules are JSON data checked against a fixed set of keys; nothing in them is
run. The Kiro handoff redacts secret-looking settings and contains no file
contents.

---

## 7. Background Operation

Background monitoring should be limited and controlled.

Requirements:
- Avoid unnecessary resource consumption.
- Monitor only permitted locations.
- Avoid excessive filesystem polling.
- Handle application shutdown correctly.
- Recover gracefully from errors.
- Do not hide security-relevant activity from the user.

---

## 8. External Integrations

Any future browser, cloud or third-party integration must be evaluated separately.

Requirements:
- Explicit user consent.
- Minimal data sharing.
- Secure communication.
- Transparent data handling.
- No unnecessary collection of personal information.

Optional cloud functionality must not become a requirement for core desktop maintenance.

**Asking Kiro for sorting rules (Intelligence page).** This is the one place the app sends anything off the computer, and only when the user presses "Ask Kiro".

- It is refused while "Keep everything on this machine" is on (the default). The user must turn that off first.
- What is sent is the handoff: file types, folder names (home shown as `~`), counts, scores and settings. Never file contents, never file names, never secret-looking settings.
- The app starts the installed `kiro-cli` in headless mode with no tools allowed, so Kiro can only answer in text. It never installs or downloads anything. The prompt goes in on standard input.
- Kiro's answer is only shown as plain text and parsed as data. Its rules go through the same strict check, practice run and approval as an imported file. Nothing is learned or moved until the user approves.
- A run is stopped after three minutes and can be cancelled.
---

## 9. Security Development Principles

During development:

- Test using temporary directories.
- Never test destructive operations on important personal files.
- Validate filesystem paths.
- Handle symbolic links and permission boundaries carefully.
- Use established security libraries where appropriate.
- Keep dependencies updated.
- Never store credentials in source code.
- Test failure and recovery scenarios.

---

## 10. Long-Term Security Vision

The long-term objective is to make eSheep a trustworthy background companion that can independently handle routine tasks while maintaining clear boundaries.

The user should always understand:
- What eSheep can observe.
- What it has learned.
- What it is allowed to do.
- What actions it has performed.
- How to reverse or disable its behaviour.

**Trust is not an additional feature of eSheep. It is a requirement of the entire system.**