#pragma once

#include <QtGlobal>

namespace esheep {

class Database;

// How much the sheep trusts a learned pattern, from the user's verdicts.
//
//   score = (accepts + 1) / (total + 2)
//
// A pattern with no verdicts scores 0.5; each accept pulls it towards 1 and
// each rejection (a correction) towards 0.
class PreferenceEngine {
public:
    // accepts is clamped to 0..total and total to 0 or more.
    static double score(int accepts, int total);

    // Records one verdict for a pattern: updates its counts and stores the new
    // score as its confidence. A rejection is also recorded as a "correction"
    // behaviour event (types and folders only). Returns false if the pattern
    // does not exist or the database cannot be written.
    static bool recordOutcome(Database *db, qint64 patternId, bool accepted);
};

} // namespace esheep
