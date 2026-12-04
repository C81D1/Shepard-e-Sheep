#include "Backend.h"

#include "core/BackgroundService.h"
#include "core/FileWorker.h"
#include "core/Handoff.h"
#include "core/HandoffDocs.h"
#include "core/HelpOptions.h"
#include "core/KiroRunner.h"
#include "core/UiSettings.h"
#include "filesystem/FileScanner.h"
#include "core/ViewModels.h"
#include "intelligence/DecisionEngine.h"
#include "intelligence/LearningGraph.h"
#include "intelligence/PatternLearner.h"
#include "intelligence/PreferenceEngine.h"
#include "intelligence/RuleImport.h"
#include "memory/Database.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <utility>

using esheep::PermissionPolicy;
using esheep::UiSettings;

Backend::Backend(esheep::Database *database, QObject *parent)
    : QObject(parent)
    , m_database(database)
    , m_level(PermissionPolicy::load(database))
    , m_settings(UiSettings::load(database))
{
    m_kiro = new esheep::KiroRunner(this);
    connect(m_kiro, &esheep::KiroRunner::stateChanged, this, &Backend::onKiroStateChanged);
    connect(m_kiro, &esheep::KiroRunner::finished, this, &Backend::onKiroFinished);
    refresh();
    startFileWorker();
    // A fresh look every ten minutes (folders, storage, startup, security).
    m_background = new esheep::BackgroundService(this);
    connect(m_background, &esheep::BackgroundService::due, this, &Backend::rescan);
    m_background->start();
    startDemoIfRequested();
}

Backend::~Backend()
{
    m_fileThread.quit();
    m_fileThread.wait();
}

void Backend::startFileWorker()
{
    // The worker opens its own connection to the same file on its thread.
    const QString path = databaseReady() ? m_database->path() : QString();
    m_worker = new esheep::FileWorker(path);
    m_worker->moveToThread(&m_fileThread);
    connect(&m_fileThread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_worker, &esheep::FileWorker::scanFinished, this, &Backend::onScanFinished);
    connect(m_worker, &esheep::FileWorker::movesFinished, this, &Backend::onMovesFinished);
    connect(m_worker, &esheep::FileWorker::undoFinished, this, &Backend::onUndoFinished);
    connect(m_worker, &esheep::FileWorker::importChecked, this, &Backend::onImportChecked);
    m_fileThread.setObjectName(QStringLiteral("eSheep files"));
    m_fileThread.start(QThread::LowPriority);
    QTimer::singleShot(0, this, &Backend::rescan);
}

QStringList Backend::folders() const
{
    return m_settings.value(QStringLiteral("watched_folders")).toStringList();
}

bool Backend::duplicateCheckOff() const
{
    return m_settings.value(QStringLiteral("never_read_contents"), true).toBool();
}

QVariantList Backend::duplicates() const
{
    QVariantList out;
    for (const QVariant &v : m_allDuplicates) {
        if (!m_keptBoth.contains(v.toMap().value(QStringLiteral("keep")).toString())) {
            out.append(v);
        }
    }
    return out;
}

bool Backend::startJob(const QString &busyMessage)
{
    if (m_busy) {
        m_actionMessage = busyMessage;
        emit filesChanged();
        return false;
    }
    if (!busyMessage.isEmpty()) {
        m_actionMessage.clear(); // a new move or undo starts with a clean slate
    }
    m_busy = true;
    emit filesChanged();
    return true;
}

void Backend::rescan()
{
    if (m_busy) {
        m_rescanPending = true;
        return;
    }
    // Runs even with no watched folders: the system check still looks at the
    // system drive and startup programs. The scanner lists nothing then.
    startJob({});
    QMetaObject::invokeMethod(m_worker, "scan", Qt::QueuedConnection, Q_ARG(QStringList, folders()),
                              Q_ARG(bool, !duplicateCheckOff()), Q_ARG(int, static_cast<int>(m_level)));
}

bool Backend::tidyGroup(int index)
{
    if (index < 0 || index >= m_toTidy.size()) {
        return false;
    }
    const QVariantMap group = m_toTidy.at(index).toMap();
    QVariantList moves;
    for (const QString &source : group.value(QStringLiteral("paths")).toStringList()) {
        moves.append(QVariantMap{
            {QStringLiteral("source"), source},
            {QStringLiteral("destinationFolder"), group.value(QStringLiteral("destination"))},
            {QStringLiteral("summary"), QStringLiteral("Moved %1 to %2").arg(QFileInfo(source).fileName(),
                                                                          group.value(QStringLiteral("to")).toString())},
            {QStringLiteral("review"), false},
            {QStringLiteral("patternId"), group.value(QStringLiteral("patternId"), -1)},
        });
    }
    if (moves.isEmpty() || !startJob(QStringLiteral("I'm still busy; try again in a moment."))) {
        return false;
    }
    QMetaObject::invokeMethod(m_worker, "moveFiles", Qt::QueuedConnection, Q_ARG(QStringList, folders()),
                              Q_ARG(QVariantList, moves), Q_ARG(int, static_cast<int>(m_level)));
    return true;
}

bool Backend::setAsideDuplicates(int index)
{
    const QVariantList visible = duplicates();
    if (index < 0 || index >= visible.size()) {
        return false;
    }
    QVariantList moves;
    for (const QString &source : visible.at(index).toMap().value(QStringLiteral("extras")).toStringList()) {
        moves.append(QVariantMap{{QStringLiteral("source"), source}, {QStringLiteral("review"), true}});
    }
    if (moves.isEmpty() || !startJob(QStringLiteral("I'm still busy; try again in a moment."))) {
        return false;
    }
    QMetaObject::invokeMethod(m_worker, "moveFiles", Qt::QueuedConnection, Q_ARG(QStringList, folders()),
                              Q_ARG(QVariantList, moves), Q_ARG(int, static_cast<int>(m_level)));
    return true;
}

bool Backend::keepBoth(int index)
{
    const QVariantList visible = duplicates();
    if (index < 0 || index >= visible.size()) {
        return false;
    }
    m_keptBoth.insert(visible.at(index).toMap().value(QStringLiteral("keep")).toString());
    emit filesChanged();
    return true;
}

bool Backend::undoAction(qint64 id)
{
    if (!startJob(QStringLiteral("I'm still busy; try again in a moment."))) {
        return false;
    }
    QMetaObject::invokeMethod(m_worker, "undo", Qt::QueuedConnection, Q_ARG(QStringList, folders()),
                              Q_ARG(qint64, id), Q_ARG(int, static_cast<int>(m_level)));
    return true;
}

bool Backend::checkDestination(const QString &folderIn, QString *canonical, QString *why) const
{
    QString folder = folderIn.trimmed();
    if (folder.startsWith(QLatin1String("file:"), Qt::CaseInsensitive)) {
        folder = QUrl(folder).toLocalFile();
    }
    if (folder.isEmpty() || !QFileInfo(folder).isDir()) {
        *why = QStringLiteral("I can't find that folder.");
        return false;
    }
    if (!esheep::FileScanner::isInside(folder, folders())) {
        *why = QStringLiteral("That folder is outside the folders I look after.");
        return false;
    }
    *canonical = esheep::FileScanner::canonical(folder);
    for (const QString &part : canonical->split(QLatin1Char('/'))) {
        if (part.compare(QLatin1String(esheep::FileScanner::reviewFolderName), Qt::CaseInsensitive) == 0) {
            *why = QStringLiteral("The review folder is only for duplicates.");
            return false;
        }
    }
    return true;
}

bool Backend::setPatternRule(qint64 id, const QString &fileType, const QString &folder)
{
    const auto refuse = [this](const QString &why) {
        setLearningMessage(why);
        return false;
    };
    if (!databaseReady()) {
        return refuse(QStringLiteral("I can't keep notes right now."));
    }
    const std::optional<esheep::FilePattern> p = m_database->pattern(id);
    if (!p) {
        return refuse(QStringLiteral("I can't find that pattern any more."));
    }
    const QString type = esheep::PatternLearner::normaliseType(fileType);
    if (type.isEmpty()) {
        return refuse(QStringLiteral("A file type is 1 to 20 letters or digits, like pdf or jpg."));
    }
    QString destination, why;
    if (!checkDestination(folder, &destination, &why)) {
        return refuse(why);
    }
    if (esheep::FileScanner::canonical(p->sourceFolder).compare(destination, Qt::CaseInsensitive) == 0) {
        return refuse(QStringLiteral("Those files are already in that folder."));
    }
    if (!m_database->updatePatternRule(id, type, destination)) {
        return refuse(QStringLiteral("I couldn't save that: %1.").arg(m_database->lastError()));
    }
    // A changed rule has not been approved yet: it may not act on its own
    // until the user allows it again.
    const QString scope = QStringLiteral("pattern:%1").arg(id);
    if (m_database->isAuthorised(esheep::Action::MoveFile, scope)) {
        m_database->revokePermission(esheep::Action::MoveFile, scope);
    }
    m_learningMessage = QStringLiteral("Saved: .%1 files go to %2. I'll ask before acting on it.")
                            .arg(type, QDir(destination).dirName());
    emit importChanged();
    refresh();
    rescan();
    return true;
}

bool Backend::moveLooseFile(int index, const QString &folderIn)
{
    if (index < 0 || index >= m_looseFiles.size()) {
        return false;
    }
    QString canonical, why;
    if (!checkDestination(folderIn, &canonical, &why)) {
        m_actionMessage = why;
        emit filesChanged();
        return false;
    }
    const QVariantMap file = m_looseFiles.at(index).toMap();
    const QString source = file.value(QStringLiteral("path")).toString();
    if (!startJob(QStringLiteral("I'm still busy; try again in a moment."))) {
        return false;
    }
    const QVariantList moves{QVariantMap{
        {QStringLiteral("source"), source},
        {QStringLiteral("destinationFolder"), canonical},
        {QStringLiteral("summary"), QStringLiteral("Moved %1 to %2").arg(QFileInfo(source).fileName(), QDir(canonical).dirName())},
        {QStringLiteral("review"), false},
        {QStringLiteral("learn"), m_settings.value(QStringLiteral("learn_from_moves"), true).toBool()},
    }};
    QMetaObject::invokeMethod(m_worker, "moveFiles", Qt::QueuedConnection, Q_ARG(QStringList, folders()),
                              Q_ARG(QVariantList, moves), Q_ARG(int, static_cast<int>(m_level)));
    return true;
}

void Backend::onScanFinished(const QVariantMap &result)
{
    m_busy = false;
    const int previousTidy = m_toTidy.size();
    m_toTidy = result.value(QStringLiteral("toTidy")).toList();
    m_looseFiles = result.value(QStringLiteral("looseFiles")).toList();
    QSet<QString> previousFlags;
    for (const QVariant &v : std::as_const(m_flaggedItems)) {
        previousFlags.insert(v.toMap().value(QStringLiteral("key")).toString());
    }
    m_flaggedItems = result.value(QStringLiteral("flaggedItems")).toList();
    m_statusRows = result.value(QStringLiteral("statusRows")).toList();
    m_storageBreakdown = result.value(QStringLiteral("storageBreakdown")).toList();
    m_healthNotes = result.value(QStringLiteral("healthNotes")).toList();
    m_startupApps = result.value(QStringLiteral("startupApps")).toList();
    m_healthScore = result.value(QStringLiteral("healthScore"), -1).toInt();
    m_storage = result.value(QStringLiteral("storage")).toMap();
    m_lowSpace = result.value(QStringLiteral("lowSpace")).toBool();
    int newFlags = 0;
    for (const QVariant &v : std::as_const(m_flaggedItems)) {
        newFlags += previousFlags.contains(v.toMap().value(QStringLiteral("key")).toString()) ? 0 : 1;
    }
    if (newFlags > 0) {
        say(newFlags == 1 ? QStringLiteral("Something caught my eye. Have a look in Security?")
                          : QStringLiteral("%1 things caught my eye. Have a look in Security?").arg(newFlags),
            QStringLiteral("concerned"));
    }
    updateHome();
    const int autoMoved = result.value(QStringLiteral("autoMoved")).toInt();
    // The scan may have noted gaps; re-read so the gap log and map include them.
    refresh();
    if (autoMoved > 0) {
        notifyTaskCompleted(autoMoved == 1 ? QStringLiteral("I tidied 1 file by myself. You can undo it.")
                                           : QStringLiteral("I tidied %1 files by myself. You can undo them.").arg(autoMoved));
    } else if (m_toTidy.size() > previousTidy) {
        say(m_toTidy.size() == 1 ? QStringLiteral("I think I know where something goes. Want a look?")
                                 : QStringLiteral("I've got %1 things ready to tidy.").arg(m_toTidy.size()),
            QStringLiteral("curious"));
    }
    const QStringList autoErrors = result.value(QStringLiteral("autoErrors")).toStringList();
    if (!autoErrors.isEmpty()) {
        m_actionMessage = autoErrors.first();
    }
    m_allDuplicates = result.value(QStringLiteral("duplicates")).toList();
    const int unreadable = result.value(QStringLiteral("unreadable")).toInt();
    m_scanMessage = unreadable > 0
                        ? QStringLiteral("I couldn't open %1 file(s), so I left them out.").arg(unreadable)
                        : QString();
    if (result.value(QStringLiteral("truncated")).toBool()) {
        m_scanMessage = QStringLiteral("There are a lot of files here; I only looked at the first 20,000.");
    }
    emit filesChanged();
    if (m_rescanPending) {
        m_rescanPending = false;
        rescan();
    }
}

void Backend::onMovesFinished(const QVariantMap &result)
{
    m_busy = false;
    const int moved = result.value(QStringLiteral("moved")).toInt();
    const QStringList errors = result.value(QStringLiteral("errors")).toStringList();
    m_actionMessage = errors.isEmpty() ? QString() : errors.first();
    if (errors.size() > 1) {
        m_actionMessage += QStringLiteral(" (and %1 more)").arg(errors.size() - 1);
    }
    emit filesChanged();
    refresh();
    if (moved > 0) {
        notifyTaskCompleted(moved == 1 ? QStringLiteral("Moved 1 file.") : QStringLiteral("Moved %1 files.").arg(moved));
    }
    const QStringList learnedTypes = result.value(QStringLiteral("learnedTypes")).toStringList();
    if (!learnedTypes.isEmpty()) {
        say(QStringLiteral("Noted: .%1 files from there go in that folder. I'll ask next time.").arg(learnedTypes.first()),
            QStringLiteral("curious"));
    }
    rescan();
}

void Backend::onUndoFinished(const QVariantMap &result)
{
    m_busy = false;
    m_actionMessage = result.value(QStringLiteral("ok")).toBool() ? QString()
                                                               : result.value(QStringLiteral("error")).toString();
    if (result.value(QStringLiteral("corrected")).toBool()) {
        say(QStringLiteral("Put it back. I'll remember that wasn't right."), QStringLiteral("info"));
    }
    emit filesChanged();
    refresh();
    rescan();
}

bool Backend::databaseReady() const
{
    return m_database && m_database->isOpen();
}

void Backend::refresh()
{
    namespace views = esheep::views;
    const QDateTime now = QDateTime::currentDateTimeUtc();
    QList<esheep::FilePattern> patterns;
    QList<esheep::ActionRecord> actions;
    if (databaseReady()) {
        patterns = m_database->patterns();
        actions = m_database->actions(200);
    }
    m_learnedPatterns = views::learnedPatterns(patterns);
    // Learning details for each pattern row, matched by id.
    for (int i = 0; i < m_learnedPatterns.size(); ++i) {
        QVariantMap row = m_learnedPatterns.at(i).toMap();
        const qint64 rowId = row.value(QStringLiteral("id")).toLongLong();
        const auto found = std::find_if(patterns.cbegin(), patterns.cend(),
                                        [rowId](const esheep::FilePattern &p) { return p.id == rowId; });
        if (found == patterns.cend()) {
            continue;
        }
        const esheep::FilePattern &p = *found;
        const double score = esheep::PreferenceEngine::score(p.accepts, p.total);
        const bool granted = databaseReady()
                             && m_database->isAuthorised(esheep::Action::MoveFile, QStringLiteral("pattern:%1").arg(p.id));
        row.insert(QStringLiteral("score"), score);
        row.insert(QStringLiteral("examples"), p.total);
        row.insert(QStringLiteral("verdict"),
                   QString::fromLatin1(esheep::DecisionEngine::name(
                       esheep::DecisionEngine::decide(score, p.total, m_level, granted))));
        row.insert(QStringLiteral("canAutomate"), score >= esheep::DecisionEngine::actThreshold
                                                      && p.total >= esheep::DecisionEngine::minExamplesToAct);
        row.insert(QStringLiteral("automated"), granted);
        row.insert(QStringLiteral("type"), p.fileType);
        row.insert(QStringLiteral("source"), p.sourceFolder);
        row.insert(QStringLiteral("destination"), p.destinationFolder);
        row.insert(QStringLiteral("accepts"), p.accepts);
        m_learnedPatterns[i] = row;
    }
    m_learningGraph = esheep::LearningGraph::build(patterns, databaseReady() ? m_database->events(500) : QList<esheep::BehaviourEvent>{},
                                                   databaseReady() ? m_database->gaps(100) : QList<esheep::GapEntry>{})
                          .toMap();
    m_gapLog.clear();
    if (databaseReady()) {
        for (const esheep::GapEntry &g : m_database->gaps(50)) {
            m_gapLog.append(QVariantMap{
                {QStringLiteral("id"), g.id},
                {QStringLiteral("kind"), g.kind},
                {QStringLiteral("detail"), g.detail},
                {QStringLiteral("count"), g.count},
                {QStringLiteral("when"), g.lastSeen.toLocalTime().toString(QStringLiteral("d MMM"))},
            });
        }
    }
    m_learningConfidence = views::learningConfidence(patterns);
    m_patternsThisWeek = views::patternsThisWeek(patterns, now);
    m_activityLog = views::activityLog(actions, now);
    m_recentActions = views::recentActions(actions, now);
    m_ledgerHistory = views::ledgerHistory(actions, now);
    m_activitySummary = views::activitySummary(actions, now);
    emit memoryChanged();
}

QVariantList Backend::watchedFolders() const
{
    return esheep::views::watchedFolders(m_settings.value(QStringLiteral("watched_folders")).toStringList());
}

bool Backend::setSetting(const QString &key, const QVariant &value)
{
    QVariant normalized;
    if (!UiSettings::validate(key, value, &normalized)) {
        qWarning() << "[eSheep] ignored invalid setting" << key << value;
        return false;
    }
    if (m_settings.value(key) == normalized) {
        return true;
    }
    m_settings.insert(key, normalized);
    if (!UiSettings::save(m_database, key, normalized)) {
        qWarning() << "[eSheep] setting" << key << "changed for this session only (not saved)";
    }
    emit settingsChanged();
    if (key == QLatin1String("watched_folders") || key == QLatin1String("never_read_contents")) {
        rescan();
    }
    return true;
}

bool Backend::addWatchedFolder(const QString &path)
{
    QString normalized, reason;
    if (!esheep::FileScanner::validateWatchedFolder(path, &normalized, &reason)) {
        m_actionMessage = QStringLiteral("I can't watch that: %1.").arg(reason);
        emit filesChanged();
        return false;
    }
    QStringList paths = m_settings.value(QStringLiteral("watched_folders")).toStringList();
    if (paths.contains(normalized, Qt::CaseInsensitive)) {
        return true;
    }
    paths << normalized;
    return setSetting(QStringLiteral("watched_folders"), paths);
}

bool Backend::removeWatchedFolder(const QString &path)
{
    QStringList paths = m_settings.value(QStringLiteral("watched_folders")).toStringList();
    if (paths.removeAll(path.trimmed()) == 0) {
        return false;
    }
    return setSetting(QStringLiteral("watched_folders"), paths);
}

bool Backend::confirmPattern(qint64 id)
{
    if (!databaseReady()) {
        return false;
    }
    const std::optional<esheep::FilePattern> p = m_database->pattern(id);
    if (!p || !m_database->updatePattern(id, p->confidence, !p->confirmed)) {
        return false;
    }
    refresh();
    return true;
}

bool Backend::forgetPattern(qint64 id)
{
    if (!databaseReady() || !m_database->removePattern(id)) {
        return false;
    }
    refresh();
    return true;
}

bool Backend::forgetEverything()
{
    if (!databaseReady()) {
        return false;
    }
    const bool ok = m_database->clearPatterns() && m_database->clearPreferences() && m_database->clearEvents()
                    && m_database->clearGaps();
    refresh();
    return ok;
}

// ---- security -----------------------------------------------------------------

bool Backend::dismissFlag(int index)
{
    if (index < 0 || index >= m_flaggedItems.size()) {
        return false;
    }
    const QVariantMap flag = m_flaggedItems.at(index).toMap();
    if (databaseReady()) {
        // Remembered, so the same warning does not come back on the next scan.
        m_database->setPreference(QStringLiteral("dismissed_flag"), flag.value(QStringLiteral("key")).toString(),
                                  flag.value(QStringLiteral("reason")).toString(), 1.0);
    }
    m_flaggedItems.removeAt(index);
    for (int i = 0; i < m_flaggedItems.size(); ++i) {
        QVariantMap row = m_flaggedItems.at(i).toMap();
        row.insert(QStringLiteral("id"), i);
        m_flaggedItems[i] = row;
    }
    updateHome();
    emit filesChanged();
    return true;
}

bool Backend::setAsideFlag(int index)
{
    if (index < 0 || index >= m_flaggedItems.size()) {
        return false;
    }
    const QString source = m_flaggedItems.at(index).toMap().value(QStringLiteral("path")).toString();
    if (source.isEmpty() || !startJob(QStringLiteral("I'm still busy; try again in a moment."))) {
        return false;
    }
    const QVariantList moves{QVariantMap{{QStringLiteral("source"), source}, {QStringLiteral("review"), true}}};
    QMetaObject::invokeMethod(m_worker, "moveFiles", Qt::QueuedConnection, Q_ARG(QStringList, folders()),
                              Q_ARG(QVariantList, moves), Q_ARG(int, static_cast<int>(m_level)));
    return true;
}

QVariantList Backend::helpOptions() const
{
    return esheep::help::rank(m_flaggedItems, m_lowSpace, m_storage, m_toTidy, m_looseFiles, duplicates());
}

// ---- Home -----------------------------------------------------------------------

namespace {
// Where "Let me help" on a Home suggestion goes: a Shepard page (the same
// numbers as the left-hand list), or the Notebook window.
constexpr int suggestionPageFiles = 2;
constexpr int suggestionPageSystem = 3;
constexpr int suggestionPageSecurity = 4;
constexpr int suggestionPageSettings = 6;
constexpr int suggestionPageNotebook = -2;
} // namespace
void Backend::updateHome()
{
    const auto plural = [](qsizetype n, const QString &one, const QString &many) {
        return n == 1 ? one : many.arg(n);
    };
    m_noticed.clear();
    m_suggestions.clear();
    if (!m_flaggedItems.isEmpty()) {
        m_noticed << plural(m_flaggedItems.size(), QStringLiteral("One file caught my eye."),
                            QStringLiteral("%1 files caught my eye."));
        m_suggestions << QVariantMap{{QStringLiteral("text"), QStringLiteral("Have a look at Security.")},
                                     {QStringLiteral("tone"), QStringLiteral("rose")},
                                     {QStringLiteral("page"), suggestionPageSecurity}};
    }
    if (m_lowSpace) {
        m_noticed << QStringLiteral("A drive is nearly full.");
        m_suggestions << QVariantMap{{QStringLiteral("text"), QStringLiteral("Free up some room; System lists the big files.")},
                                     {QStringLiteral("tone"), QStringLiteral("rose")},
                                     {QStringLiteral("page"), suggestionPageSystem}};
    }
    if (!m_toTidy.isEmpty()) {
        m_noticed << plural(m_toTidy.size(), QStringLiteral("One group of files looks ready to tidy."),
                            QStringLiteral("%1 groups of files look ready to tidy."));
        const bool canMove = PermissionPolicy::decide(m_level, esheep::Action::MoveFile) != esheep::Decision::Deny;
        m_suggestions << QVariantMap{
            {QStringLiteral("text"), canMove ? QStringLiteral("Tidy what's waiting in Files.")
                                             : QStringLiteral("Raise my collar to Approve so I can tidy for you.")},
            {QStringLiteral("tone"), QStringLiteral("pasture")},
            // Raising the collar happens on the Settings page.
            {QStringLiteral("page"), canMove ? suggestionPageFiles : suggestionPageSettings}};
    }
    if (!m_looseFiles.isEmpty()) {
        m_noticed << plural(m_looseFiles.size(), QStringLiteral("One loose file I don't have a home for yet."),
                            QStringLiteral("%1 loose files I don't have homes for yet."));
        m_suggestions << QVariantMap{{QStringLiteral("text"), QStringLiteral("Show me where a loose file goes (Files).")},
                                     {QStringLiteral("tone"), QStringLiteral("wheat")},
                                     {QStringLiteral("page"), suggestionPageFiles}};
    }
    const int dups = int(duplicates().size());
    if (dups > 0) {
        m_noticed << plural(dups, QStringLiteral("One set of duplicate files."), QStringLiteral("%1 sets of duplicate files."));
    }
    if (folders().isEmpty()) {
        m_suggestions << QVariantMap{{QStringLiteral("text"), QStringLiteral("Add a folder in the Notebook so I can help.")},
                                     {QStringLiteral("tone"), QStringLiteral("slate")},
                                     {QStringLiteral("page"), suggestionPageNotebook}};
    }
}

// ---- learning ---------------------------------------------------------------

void Backend::say(const QString &text, const QString &kind)
{
    if (!m_settings.value(QStringLiteral("speech_bubbles"), true).toBool()) {
        return;
    }
    emit petSay(text, kind);
}

void Backend::setLearningMessage(const QString &text)
{
    m_learningMessage = text;
    emit importChanged();
}

bool Backend::notThere(int index)
{
    if (index < 0 || index >= m_toTidy.size() || !databaseReady()) {
        return false;
    }
    const qint64 id = m_toTidy.at(index).toMap().value(QStringLiteral("patternId"), -1).toLongLong();
    if (id < 0 || !esheep::PreferenceEngine::recordOutcome(m_database, id, false)) {
        return false;
    }
    m_toTidy.removeAt(index);
    for (int i = 0; i < m_toTidy.size(); ++i) {
        QVariantMap row = m_toTidy.at(i).toMap();
        row.insert(QStringLiteral("id"), i);
        m_toTidy[i] = row;
    }
    emit filesChanged();
    refresh();
    say(QStringLiteral("Not there? Noted. I'll ask less about that one."), QStringLiteral("info"));
    return true;
}

QVariantList Backend::search(const QString &query) const
{
    QVariantList out;
    if (!databaseReady() || query.trimmed().isEmpty()) {
        return out;
    }
    for (const esheep::SearchHit &h : m_database->search(query.trimmed())) {
        out.append(QVariantMap{
            {QStringLiteral("kind"), h.kind},
            {QStringLiteral("id"), h.id},
            {QStringLiteral("text"), h.text},
            {QStringLiteral("when"), h.when.isValid() ? h.when.toLocalTime().toString(QStringLiteral("d MMM"))
                                                      : QString()},
        });
    }
    return out;
}

bool Backend::importRules(const QString &pathOrUrl)
{
    QString path = pathOrUrl.trimmed();
    if (path.startsWith(QLatin1String("file:"), Qt::CaseInsensitive)) {
        path = QUrl(path).toLocalFile();
    }
    if (path.isEmpty() || m_pendingImport.value(QStringLiteral("state")) == QLatin1String("checking")) {
        return false;
    }
    m_pendingRules.clear();
    m_pendingImport = QVariantMap{{QStringLiteral("state"), QStringLiteral("checking")}};
    m_learningMessage = QStringLiteral("Reading the rules and practising them somewhere safe...");
    emit importChanged();
    QMetaObject::invokeMethod(m_worker, "checkImport", Qt::QueuedConnection, Q_ARG(QStringList, folders()),
                              Q_ARG(QString, path));
    return true;
}

void Backend::onImportChecked(const QVariantMap &result)
{
    const bool ok = result.value(QStringLiteral("ok")).toBool();
    const QVariantList rules = result.value(QStringLiteral("rules")).toList();
    QStringList names;
    for (const QVariant &r : rules) {
        names << r.toMap().value(QStringLiteral("name")).toString();
    }
    m_pendingRules = ok ? rules : QVariantList{};
    m_pendingImport = QVariantMap{
        {QStringLiteral("state"), ok ? QStringLiteral("ready") : QStringLiteral("rejected")},
        {QStringLiteral("errors"), result.value(QStringLiteral("errors"))},
        {QStringLiteral("names"), names},
        {QStringLiteral("ruleCount"), int(rules.size())},
        {QStringLiteral("matches"), result.value(QStringLiteral("matches"))},
    };
    m_learningMessage = ok ? QStringLiteral("%1 rule(s) passed practice. They would tidy %2 file(s). Approve to learn them.")
                                 .arg(rules.size())
                                 .arg(result.value(QStringLiteral("matches")).toInt())
                           : QStringLiteral("I didn't learn those rules; see the problems listed.");
    emit importChanged();
    if (m_importFromKiro) {
        m_importFromKiro = false;
        const QString explanation = m_kiroInfo.value(QStringLiteral("explanation")).toString();
        const int count = m_kiroInfo.value(QStringLiteral("ruleCount")).toInt();
        if (ok) {
            setKiro(QStringLiteral("done"),
                    QStringLiteral("Kiro suggested %1 rule(s) and they passed practice. Approve them below if you like them.").arg(count),
                    explanation, count);
        } else {
            setKiro(QStringLiteral("failed"),
                    QStringLiteral("Kiro's rules didn't pass my safety checks, so I didn't use them. The reasons are listed below."),
                    explanation, 0);
        }
    }
    refresh(); // a rejected import is noted in the gap log
    say(ok ? QStringLiteral("Those rules look sensible. Approve them?") : QStringLiteral("Those rules didn't check out."),
        ok ? QStringLiteral("curious") : QStringLiteral("concerned"));
}

bool Backend::approveImport()
{
    if (m_pendingImport.value(QStringLiteral("state")) != QLatin1String("ready") || m_pendingRules.isEmpty()
        || !databaseReady()) {
        return false;
    }
    QList<esheep::ImportedRule> rules;
    for (const QVariant &v : m_pendingRules) {
        rules << esheep::ImportedRule::fromMap(v.toMap());
    }
    const int added = esheep::RuleImport::apply(m_database, rules, folders());
    m_pendingRules.clear();
    m_pendingImport = QVariantMap{{QStringLiteral("state"), QStringLiteral("none")}};
    m_learningMessage = added < 0 ? QStringLiteral("I couldn't save those rules.")
                                  : QStringLiteral("Learned %1 pattern(s) from the rules. I'll still ask first.").arg(added);
    emit importChanged();
    refresh();
    rescan();
    if (added >= 0) {
        say(QStringLiteral("New rules learned. I'll ask before using them."), QStringLiteral("happy"));
    }
    return added >= 0;
}

void Backend::cancelImport()
{
    m_pendingRules.clear();
    m_pendingImport = QVariantMap{{QStringLiteral("state"), QStringLiteral("none")}};
    m_learningMessage.clear();
    emit importChanged();
}

void Backend::setKiro(const QString &state, const QString &message, const QString &explanation, int ruleCount)
{
    m_kiroInfo = QVariantMap{
        {QStringLiteral("state"), state},
        {QStringLiteral("message"), message},
        {QStringLiteral("explanation"), explanation},
        {QStringLiteral("ruleCount"), ruleCount},
        {QStringLiteral("installCommand"), esheep::KiroRunner::installCommand()},
        {QStringLiteral("installPage"), esheep::KiroRunner::installPage()},
    };
    emit kiroChanged();
}

void Backend::setKiroProgram(const QString &path)
{
    m_kiro->setProgram(path);
}

bool Backend::askKiro()
{
    if (m_kiro->running()) {
        return false;
    }
    if (!databaseReady()) {
        setKiro(QStringLiteral("blocked"), QStringLiteral("I can't read my notes right now, so I have nothing to show Kiro."));
        return false;
    }
    // Kiro is an online service, so this is the one place my notes leave the
    // computer. The user's privacy choice decides.
    if (m_settings.value(QStringLiteral("keep_local"), true).toBool()) {
        setKiro(QStringLiteral("blocked"),
                QStringLiteral("\"Keep everything on this machine\" is on, so I won't send my notes to Kiro. "
                               "Turn it off in Settings, under Privacy, if you want Kiro's help."));
        return false;
    }
    const QString folder = QDir(QFileInfo(m_database->path()).absolutePath()).filePath(QStringLiteral("kiro-workspace"));
    if (!esheep::HandoffDocs::writeWorkspace(folder)) {
        setKiro(QStringLiteral("failed"), QStringLiteral("I couldn't get a folder ready for Kiro."));
        return false;
    }
    const QString prompt = esheep::HandoffDocs::rulesPrompt(m_database, m_level, m_settings);
    say(QStringLiteral("Kiro is opening now."), QStringLiteral("info"));
    return m_kiro->ask(prompt, folder);
}

void Backend::cancelKiro()
{
    m_kiro->cancel();
}

void Backend::onKiroStateChanged()
{
    using S = esheep::KiroRunner::State;
    switch (m_kiro->state()) {
    case S::Idle:
        setKiro(QStringLiteral("idle"), QString());
        break;
    case S::Starting:
        setKiro(QStringLiteral("starting"), m_kiro->message());
        break;
    case S::Working:
        setKiro(QStringLiteral("working"), m_kiro->message());
        break;
    case S::NotInstalled:
        setKiro(QStringLiteral("notInstalled"), m_kiro->message());
        break;
    case S::Failed:
        setKiro(QStringLiteral("failed"), m_kiro->message());
        break;
    case S::Done:
        break; // onKiroFinished decides what to say
    }
}

void Backend::onKiroFinished(bool ok)
{
    if (!ok) {
        return; // the state change already told the user why
    }
    const esheep::KiroRunner::Reply reply = esheep::KiroRunner::parseReply(m_kiro->output());
    if (!reply.hasRules) {
        if (!reply.problem.isEmpty()) {
            setKiro(QStringLiteral("failed"), reply.problem, reply.explanation);
        } else {
            setKiro(QStringLiteral("done"), QStringLiteral("Kiro doesn't have any rules to suggest yet. "
                                                          "Use me for a while and ask again."),
                    reply.explanation, 0);
        }
        return;
    }
    // Kiro's rules are only a file. They get the same checks, practice run and
    // approval as any rules file; nothing is learned until the user approves.
    const QString folder = QFileInfo(m_database->path()).absolutePath();
    const QString path = QDir(folder).filePath(QStringLiteral("kiro-rules.json"));
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(reply.rulesJson) < 0 || !file.commit()) {
        setKiro(QStringLiteral("failed"), QStringLiteral("Kiro answered, but I couldn't save its rules to check them."),
                reply.explanation);
        return;
    }
    const int count = QJsonDocument::fromJson(reply.rulesJson).object().value(QStringLiteral("rules")).toArray().size();
    setKiro(QStringLiteral("done"),
            QStringLiteral("Kiro suggested %1 rule(s). I'm trying them out in a practice folder first.").arg(count),
            reply.explanation, count);
    m_importFromKiro = importRules(path);
}

QString Backend::handoffText() const
{
    return esheep::Handoff::build(m_database, m_level, m_settings);
}

QString Backend::writeHandoff()
{
    QString folder = databaseReady() ? QFileInfo(m_database->path()).absolutePath()
                                     : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString path = QDir(folder).filePath(QStringLiteral("kiro-handoff.md"));
    QSaveFile file(path);
    if (!QDir().mkpath(folder) || !file.open(QIODevice::WriteOnly | QIODevice::Text)
        || file.write(handoffText().toUtf8()) < 0 || !file.commit()) {
        setLearningMessage(QStringLiteral("I couldn't write the handoff."));
        return {};
    }
    setLearningMessage(QStringLiteral("Handoff written to %1").arg(QDir::toNativeSeparators(path)));
    say(QStringLiteral("Notes for Kiro are ready."), QStringLiteral("happy"));
    return path;
}

bool Backend::allowAutomation(qint64 patternId)
{
    if (!databaseReady()) {
        return false;
    }
    const std::optional<esheep::FilePattern> p = m_database->pattern(patternId);
    if (!p) {
        return false;
    }
    const double score = esheep::PreferenceEngine::score(p->accepts, p->total);
    if (score < esheep::DecisionEngine::actThreshold || p->total < esheep::DecisionEngine::minExamplesToAct) {
        setLearningMessage(QStringLiteral("I need a score of 0.9 and 10 answers from you before I act alone."));
        return false;
    }
    if (m_database->grantPermission(esheep::Action::MoveFile, QStringLiteral("pattern:%1").arg(patternId)) < 0) {
        return false;
    }
    setLearningMessage(m_level == esheep::PermissionLevel::Automate
                           ? QStringLiteral("I'll move these by myself now. Everything stays undoable.")
                           : QStringLiteral("Allowed. I'll only act alone once my collar is on Automate."));
    refresh();
    rescan();
    return true;
}

bool Backend::stopAutomation(qint64 patternId)
{
    if (!databaseReady()
        || !m_database->revokePermission(esheep::Action::MoveFile, QStringLiteral("pattern:%1").arg(patternId))) {
        return false;
    }
    setLearningMessage(QStringLiteral("I'll ask first again."));
    refresh();
    return true;
}

QString Backend::charm() const
{
    return PermissionPolicy::toString(m_level);
}

QStringList Backend::charmLevels() const
{
    return PermissionPolicy::levelNames();
}

bool Backend::setCharm(const QString &level)
{
    bool valid = false;
    const esheep::PermissionLevel next = PermissionPolicy::fromString(level, &valid);
    if (!valid) {
        qWarning() << "[eSheep] ignored unknown permission level" << level;
        return false;
    }
    if (next == m_level) {
        return true;
    }

    m_level = next;
    if (!PermissionPolicy::save(m_database, m_level)) {
        qWarning() << "[eSheep] permission level changed for this session only (not saved)";
    }
    emit charmChanged();
    // The level changes what the DecisionEngine may do with each pattern.
    refresh();
    rescan();
    return true;
}

void Backend::notifyTaskCompleted(const QString &summary)
{
    emit taskFinished(summary);
}

// Opening a window shows the latest data.
void Backend::handleOpenShepard()
{
    refresh();
}

void Backend::handleActivity()
{
    refresh();
}

void Backend::handleSettings()
{
    refresh();
}

void Backend::handleHelp()
{
    qInfo() << "[eSheep] Let-me-help requested";
}

// Optional: set ESHEEP_DEMO=1 to have the sheep celebrate a sample task
// periodically, purely so the reaction is visible without a real backend.
void Backend::startDemoIfRequested()
{
    if (qEnvironmentVariableIsEmpty("ESHEEP_DEMO")) {
        return;
    }

    auto *timer = new QTimer(this);
    timer->setInterval(45000);
    connect(timer, &QTimer::timeout, this, [this]() {
        notifyTaskCompleted(QStringLiteral("All tidy!"));
    });
    timer->start();
}
