#pragma once

#include <QString>

namespace esheep {

class Database;

// Learns where a type of file goes from a move the user chose.
class PatternLearner {
public:
    // After the user moved source (now at finalPath, recorded as actionId):
    // records the pattern (file type, source folder, destination folder, as
    // canonical paths), counts this move as one accepted verdict, and links
    // the move to the pattern so undoing it counts as a correction.
    // Returns the pattern id, or -1 (for example for a file with no type).
    static qint64 learnFromMove(Database *db, const QString &source, const QString &finalPath, qint64 actionId);

    // A file type typed by the user: trimmed, lower case, one leading dot
    // removed, then 1 to 20 letters or digits. Returns empty if invalid.
    static QString normaliseType(const QString &typed);
};

} // namespace esheep
