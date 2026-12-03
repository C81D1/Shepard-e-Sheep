#include "intelligence/PatternLearner.h"

#include "filesystem/FileScanner.h"
#include "intelligence/PreferenceEngine.h"
#include "memory/Database.h"

#include <QFileInfo>
#include <QRegularExpression>

namespace esheep {

qint64 PatternLearner::learnFromMove(Database *db, const QString &source, const QString &finalPath, qint64 actionId)
{
    const QString type = QFileInfo(source).suffix().toLower();
    const QString from = FileScanner::canonical(QFileInfo(source).absolutePath());
    const QString to = FileScanner::canonical(QFileInfo(finalPath).absolutePath());
    if (!db || !db->isOpen() || type.isEmpty() || from.isEmpty() || to.isEmpty() || actionId < 0) {
        return -1;
    }
    const qint64 id = db->recordPattern(type, from, to);
    if (id < 0 || !PreferenceEngine::recordOutcome(db, id, true)) {
        return -1;
    }
    db->setActionPattern(actionId, id);
    return id;
}

QString PatternLearner::normaliseType(const QString &typed)
{
    QString t = typed.trimmed().toLower();
    if (t.startsWith(QLatin1Char('.'))) {
        t.remove(0, 1);
    }
    static const QRegularExpression valid(QStringLiteral("^[a-z0-9]{1,20}$"));
    return valid.match(t).hasMatch() ? t : QString();
}

} // namespace esheep
