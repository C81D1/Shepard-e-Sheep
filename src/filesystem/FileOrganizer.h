#pragma once

#include "security/PermissionPolicy.h"

#include <QString>
#include <QStringList>

namespace esheep {

class Database;

struct MoveOutcome {
    bool ok = false;
    QString error;        // plain words, for the UI
    qint64 actionId = -1; // the action_history row, when one was written
    QString finalPath;    // where the file ended up
};

// Moves files inside permitted folders, following docs/SECURITY.md section 4:
//   1. validate the source, 2. validate the destination, 3. check the
//   permission, 4. check for name conflicts, 5. confirm it can be done safely
//   (a same-volume rename that fails rather than replaces), 6. record it.
// It never deletes or overwrites a user file.
class FileOrganizer {
public:
    // db is required: a move that cannot be recorded is not made.
    FileOrganizer(Database *db, QStringList permittedFolders);

    // Moves source into destinationFolder (created if missing, inside the
    // permitted folders). userApproved: the user asked for this move just now.
    // patternId: the learned pattern that suggested the move, kept with the
    // record so an undo can count as a correction.
    MoveOutcome move(const QString &source, const QString &destinationFolder, const QString &summary,
                     PermissionLevel level, bool userApproved, bool authorisedBefore = false,
                     qint64 patternId = -1);

    // Moves an extra duplicate copy into the review folder of the permitted
    // folder that holds it.
    MoveOutcome moveToReview(const QString &source, PermissionLevel level, bool userApproved);

    // Moves a completed move back. Refuses if something is now at the original
    // path, if the moved file is gone, or if the policy denies the move.
    MoveOutcome undo(qint64 actionId, PermissionLevel level, bool userApproved);

    // The review folder for a file: "<permitted folder>/eSheep Review".
    // Empty if the file is not inside a permitted folder.
    QString reviewFolderFor(const QString &path) const;

    // A name in folder that does not exist yet: "name.ext", then
    // "name (2).ext", "name (3).ext"... Empty if none is free (after 999).
    static QString freeName(const QString &folder, const QString &fileName);

private:
    MoveOutcome checkPolicy(PermissionLevel level, bool userApproved, bool authorisedBefore) const;
    QString permittedRootOf(const QString &path) const;

    Database *m_db;
    QStringList m_roots;
};

} // namespace esheep
