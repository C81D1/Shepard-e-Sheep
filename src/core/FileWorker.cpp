#include "core/FileWorker.h"

#include "filesystem/DuplicateDetector.h"
#include "filesystem/FileOrganizer.h"
#include "filesystem/FileScanner.h"
#include "intelligence/DecisionEngine.h"
#include "intelligence/PatternLearner.h"
#include "intelligence/PreferenceEngine.h"
#include "intelligence/RuleImport.h"
#include "memory/Database.h"
#include "security/SecurityMonitor.h"
#include "system/SystemMonitor.h"

#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QSet>
#include <QTemporaryDir>

#include <algorithm>

namespace esheep {

namespace {

Qt::CaseSensitivity pathCase()
{
#ifdef Q_OS_WIN
    return Qt::CaseInsensitive;
#else
    return Qt::CaseSensitive;
#endif
}

bool samePath(const QString &a, const QString &b)
{
    return QDir::cleanPath(QDir::fromNativeSeparators(a)).compare(QDir::cleanPath(QDir::fromNativeSeparators(b)),
                                                                  pathCase()) == 0;
}

QString pathKey(const QString &p)
{
    const QString c = QDir::cleanPath(QDir::fromNativeSeparators(p));
    return pathCase() == Qt::CaseInsensitive ? c.toLower() : c;
}

QString folderLabel(const QString &path)
{
    const QString name = QDir(path).dirName();
    return name.isEmpty() ? path : name;
}

QString sizeLabel(qint64 bytes)
{
    static const QLocale english(QLocale::English, QLocale::UnitedKingdom);
    return english.formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
}

// At most this many "no rule" gaps are noted per scan, so the log stays short.
constexpr int maxNoRuleGapsPerScan = 50;
// At most this many loose files are listed per scan.
constexpr int maxLooseFiles = 50;

// The "Leave it" answers, stored as preferences in this category.
const QString kDismissedFlags = QStringLiteral("dismissed_flag");

QVariantList flagsToList(const QList<SecurityFlag> &flags)
{
    QVariantList out;
    for (const SecurityFlag &f : flags) {
        out << QVariantMap{
            {QStringLiteral("id"), int(out.size())},
            {QStringLiteral("path"), f.path},
            {QStringLiteral("name"), f.name},
            {QStringLiteral("reason"), f.reason},
            {QStringLiteral("detail"), f.detail},
            {QStringLiteral("severity"), f.severity},
            {QStringLiteral("key"), f.key},
        };
    }
    return out;
}

} // namespace

FileWorker::FileWorker(const QString &databasePath, QObject *parent)
    : QObject(parent)
    , m_path(databasePath)
{
}

FileWorker::~FileWorker() = default;

Database *FileWorker::database()
{
    if (!m_db) {
        // Created on first use, so it belongs to this worker's thread.
        m_db = std::make_unique<Database>(
            QStringLiteral("esheep-files-%1").arg(reinterpret_cast<quintptr>(this)));
        if (m_path.isEmpty() || !m_db->open(m_path)) {
            // Stays closed; callers check isOpen().
        }
    }
    return m_db.get();
}

void FileWorker::scan(const QStringList &folders, bool hashDuplicates, int level)
{
    const auto permission = static_cast<PermissionLevel>(level);
    ScanResult scan = FileScanner::scan(folders);
    QVariantMap out;
    out.insert(QStringLiteral("skipped"), int(scan.skipped.size()));
    out.insert(QStringLiteral("truncated"), scan.truncated);
    out.insert(QStringLiteral("hashed"), hashDuplicates);

    QVariantList tidy;
    int autoMoved = 0;
    QStringList autoErrors;
    QSet<QString> movedAway;
    QVariantList loose;
    Database *db = database();
    if (db->isOpen()) {
        const QList<FilePattern> patterns = db->patterns();
        FileOrganizer organizer(db, folders);
        for (const FilePattern &p : patterns) {
            if (!FileScanner::isInside(p.destinationFolder, folders) || samePath(p.sourceFolder, p.destinationFolder)) {
                continue;
            }
            QStringList paths;
            for (const ScannedFile &f : scan.files) {
                if (f.fileType.compare(p.fileType, Qt::CaseInsensitive) == 0 && samePath(f.folder, p.sourceFolder)) {
                    paths << f.path;
                }
            }
            if (paths.isEmpty()) {
                continue;
            }
            const double score = PreferenceEngine::score(p.accepts, p.total);
            const bool granted = db->isAuthorised(Action::MoveFile, QStringLiteral("pattern:%1").arg(p.id));
            const Verdict verdict = DecisionEngine::decide(score, p.total, permission, granted);
            if (verdict == Verdict::Observe) {
                continue;
            }
            if (verdict == Verdict::Act) {
                for (const QString &source : paths) {
                    const MoveOutcome o = organizer.move(
                        source, p.destinationFolder,
                        QStringLiteral("Moved %1 to %2 by myself").arg(QFileInfo(source).fileName(),
                                                                      folderLabel(p.destinationFolder)),
                        permission, false, true, p.id);
                    if (o.ok) {
                        ++autoMoved;
                        movedAway.insert(pathKey(source));
                    } else {
                        autoErrors << QFileInfo(source).fileName() + QStringLiteral(": ") + o.error;
                        db->noteGap(QStringLiteral("refused"),
                                    QStringLiteral(".%1 to %2: %3").arg(p.fileType, p.destinationFolder, o.error));
                    }
                }
                continue;
            }
            tidy.append(QVariantMap{
                {QStringLiteral("id"), int(tidy.size())},
                {QStringLiteral("patternId"), p.id},
                {QStringLiteral("type"), p.fileType},
                {QStringLiteral("from"), folderLabel(p.sourceFolder)},
                {QStringLiteral("desc"), paths.size() == 1 ? QStringLiteral("1 %1 file").arg(p.fileType)
                                                           : QStringLiteral("%1 %2 files").arg(paths.size()).arg(p.fileType)},
                {QStringLiteral("to"), folderLabel(p.destinationFolder)},
                {QStringLiteral("destination"), p.destinationFolder},
                {QStringLiteral("paths"), paths},
                {QStringLiteral("score"), score},
            });
        }

        // Gaps: loose files at the top of a watched folder that no pattern
        // covers. Types and folders only.
        QSet<QString> covered, noted;
        for (const FilePattern &p : patterns) {
            covered.insert(p.fileType.toLower() + QLatin1Char('|') + pathKey(p.sourceFolder));
        }
        QStringList roots;
        for (const QString &f : folders) {
            const QString c = FileScanner::canonical(f);
            if (!c.isEmpty()) {
                roots << pathKey(c);
            }
        }
        for (const ScannedFile &f : scan.files) {
            const QString key = f.fileType.toLower() + QLatin1Char('|') + pathKey(f.folder);
            if (f.fileType.isEmpty() || !roots.contains(pathKey(f.folder)) || covered.contains(key)) {
                continue;
            }
            // Loose files: the user can show the sheep where they go.
            if (loose.size() < maxLooseFiles) {
                loose.append(QVariantMap{
                    {QStringLiteral("id"), int(loose.size())},
                    {QStringLiteral("path"), f.path},
                    {QStringLiteral("name"), f.fileName},
                    {QStringLiteral("type"), f.fileType},
                    {QStringLiteral("folder"), folderLabel(f.folder)},
                    {QStringLiteral("folderPath"), f.folder},
                });
            }
            if (noted.contains(key) || noted.size() >= maxNoRuleGapsPerScan) {
                continue;
            }
            noted.insert(key);
            db->noteGap(QStringLiteral("no_rule"), QStringLiteral(".%1 in %2").arg(f.fileType, f.folder));
        }
    }
    out.insert(QStringLiteral("looseFiles"), loose);
    if (!movedAway.isEmpty()) {
        scan.files.erase(std::remove_if(scan.files.begin(), scan.files.end(),
                                        [&](const ScannedFile &f) { return movedAway.contains(pathKey(f.path)); }),
                         scan.files.end());
    }
    out.insert(QStringLiteral("files"), int(scan.files.size()));
    out.insert(QStringLiteral("toTidy"), tidy);
    out.insert(QStringLiteral("autoMoved"), autoMoved);
    out.insert(QStringLiteral("autoErrors"), autoErrors);

    QVariantList dups;
    QStringList unreadable;
    if (hashDuplicates) {
        for (const DuplicateGroup &g : DuplicateDetector::find(scan.files, &unreadable)) {
            QStringList extras, extraNames;
            for (int i = 1; i < g.files.size(); ++i) {
                extras << g.files[i].path;
                extraNames << g.files[i].fileName;
            }
            dups.append(QVariantMap{
                {QStringLiteral("id"), int(dups.size())},
                {QStringLiteral("a"), g.files.first().fileName},
                {QStringLiteral("b"), extraNames.join(QStringLiteral(", "))},
                {QStringLiteral("size"), sizeLabel(g.size)},
                {QStringLiteral("keep"), g.files.first().path},
                {QStringLiteral("extras"), extras},
            });
        }
    }
    if (db->isOpen()) {
        QSet<QString> folderSeen;
        for (const QString &u : unreadable) {
            const QString folder = QFileInfo(u).absolutePath();
            if (!folderSeen.contains(pathKey(folder))) {
                folderSeen.insert(pathKey(folder));
                db->noteGap(QStringLiteral("unreadable"), QStringLiteral("a file in %1 could not be opened").arg(folder));
            }
        }
    }
    out.insert(QStringLiteral("duplicates"), dups);
    out.insert(QStringLiteral("unreadable"), int(unreadable.size()));

    // Security: names, folders and Windows' download mark only.
    QSet<QString> dismissed;
    if (db->isOpen()) {
        for (const Preference &p : db->preferences(kDismissedFlags)) {
            dismissed.insert(p.key);
        }
    }
    const QList<SecurityFlag> flags = SecurityMonitor::check(scan.files, dismissed);
    out.insert(QStringLiteral("flaggedItems"), flagsToList(flags));

    // System: storage, what fills the watched folders, startup programs.
    const SystemReport sys = SystemMonitor::build(SystemMonitor::drivesFor(folders), scan.files,
                                                  SystemMonitor::startupEntries(), int(folders.size()),
                                                  int(flags.size()));
    out.insert(QStringLiteral("healthScore"), sys.healthScore);
    out.insert(QStringLiteral("storage"), sys.storage);
    out.insert(QStringLiteral("storageBreakdown"), sys.storageBreakdown);
    out.insert(QStringLiteral("healthNotes"), sys.healthNotes);
    out.insert(QStringLiteral("statusRows"), sys.statusRows);
    out.insert(QStringLiteral("startupApps"), sys.startupApps);
    out.insert(QStringLiteral("lowSpace"), sys.lowSpace);
    emit scanFinished(out);
}

void FileWorker::moveFiles(const QStringList &folders, const QVariantList &moves, int level)
{
    Database *db = database();
    FileOrganizer organizer(db, folders);
    const auto permission = static_cast<PermissionLevel>(level);
    const bool blocked = PermissionPolicy::decide(permission, Action::MoveFile) == Decision::Deny;
    int moved = 0, failed = 0;
    QStringList errors;
    QSet<qint64> acceptedPatterns;
    int learned = 0;
    QStringList learnedTypes;
    for (const QVariant &v : moves) {
        const QVariantMap m = v.toMap();
        const QString source = m.value(QStringLiteral("source")).toString();
        const qint64 patternId = m.value(QStringLiteral("patternId"), -1).toLongLong();
        const QString destination = m.value(QStringLiteral("destinationFolder")).toString();
        const MoveOutcome o = m.value(QStringLiteral("review")).toBool()
                                  ? organizer.moveToReview(source, permission, true)
                                  : organizer.move(source, destination, m.value(QStringLiteral("summary")).toString(),
                                                   permission, true, false, patternId);
        if (o.ok) {
            ++moved;
            if (patternId >= 0) {
                acceptedPatterns.insert(patternId);
            } else if (m.value(QStringLiteral("learn")).toBool()
                       && PatternLearner::learnFromMove(db, source, o.finalPath, o.actionId) >= 0) {
                ++learned;
                learnedTypes << QFileInfo(source).suffix().toLower();
            }
        } else {
            ++failed;
            errors << QFileInfo(source).fileName() + QStringLiteral(": ") + o.error;
            if (db->isOpen()) {
                const QString type = QFileInfo(source).suffix().toLower();
                db->noteGap(blocked ? QStringLiteral("blocked") : QStringLiteral("refused"),
                            QStringLiteral(".%1 to %2: %3")
                                .arg(type, destination.isEmpty() ? QStringLiteral("review") : destination, o.error));
            }
        }
    }
    // One click is one verdict per pattern.
    for (const qint64 id : acceptedPatterns) {
        PreferenceEngine::recordOutcome(db, id, true);
    }
    emit movesFinished(QVariantMap{
        {QStringLiteral("moved"), moved},
        {QStringLiteral("failed"), failed},
        {QStringLiteral("errors"), errors},
        {QStringLiteral("learned"), learned},
        {QStringLiteral("learnedTypes"), learnedTypes},
    });
}

void FileWorker::undo(const QStringList &folders, qint64 actionId, int level)
{
    Database *db = database();
    const std::optional<ActionRecord> record = db->isOpen() ? db->action(actionId) : std::nullopt;
    FileOrganizer organizer(db, folders);
    const MoveOutcome o = organizer.undo(actionId, static_cast<PermissionLevel>(level), true);
    if (o.ok && record && record->patternId >= 0) {
        // The pattern got it wrong: a correction.
        PreferenceEngine::recordOutcome(db, record->patternId, false);
    }
    emit undoFinished(QVariantMap{{QStringLiteral("ok"), o.ok},
                                  {QStringLiteral("error"), o.error},
                                  {QStringLiteral("corrected"), o.ok && record && record->patternId >= 0}});
}

void FileWorker::checkImport(const QStringList &folders, const QString &path)
{
    QVariantMap out;
    const ImportCheck check = RuleImport::parseFile(path);
    QVariantList rules;
    for (const ImportedRule &r : check.rules) {
        rules.append(r.toMap());
    }
    out.insert(QStringLiteral("rules"), rules);
    QStringList errors = check.errors;
    bool practised = false;
    int matches = 0;
    if (check.ok) {
        QTemporaryDir practice;
        if (!practice.isValid()) {
            errors << QStringLiteral("I couldn't make a practice folder.");
        } else {
            const PracticeResult pr = RuleImport::practise(check.rules, practice.path());
            practised = pr.ok;
            errors << pr.failures;
        }
        if (practised) {
            matches = RuleImport::preview(check.rules, folders, FileScanner::scan(folders).files);
        }
    }
    Database *db = database();
    if (!errors.isEmpty() && db->isOpen()) {
        db->noteGap(QStringLiteral("import_rejected"), errors.first());
    }
    out.insert(QStringLiteral("ok"), check.ok && practised && errors.isEmpty());
    out.insert(QStringLiteral("errors"), errors);
    out.insert(QStringLiteral("practised"), practised);
    out.insert(QStringLiteral("matches"), matches);
    emit importChecked(out);
}

} // namespace esheep
