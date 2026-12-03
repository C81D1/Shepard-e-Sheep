#include "intelligence/PreferenceEngine.h"

#include "memory/Database.h"

#include <algorithm>

namespace esheep {

double PreferenceEngine::score(int accepts, int total)
{
    total = std::max(0, total);
    accepts = std::clamp(accepts, 0, total);
    return (double(accepts) + 1.0) / (double(total) + 2.0);
}

bool PreferenceEngine::recordOutcome(Database *db, qint64 patternId, bool accepted)
{
    if (!db || !db->isOpen()) {
        return false;
    }
    const std::optional<FilePattern> p = db->pattern(patternId);
    if (!p) {
        return false;
    }
    const double next = score(p->accepts + (accepted ? 1 : 0), p->total + 1);
    if (!db->addPatternVerdict(patternId, accepted, next)) {
        return false;
    }
    if (!accepted) {
        BehaviourEvent e;
        e.kind = QStringLiteral("correction");
        e.fileType = p->fileType;
        e.sourceFolder = p->sourceFolder;
        e.destinationFolder = p->destinationFolder;
        e.detail = QStringLiteral("pattern %1 was not right").arg(patternId);
        db->addEvent(e);
    }
    return true;
}

} // namespace esheep
