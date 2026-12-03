#include "memory/Database.h"

#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStringList>
#include <QTimeZone>
#include <QVariant>

#include <cmath>
#include <limits>

namespace esheep {

namespace {

// ---- migration steps ------------------------------------------------------
// Step N upgrades a database from version N-1 to N. Steps are only ever
// added, never edited, once released. Fixed statements with no user input.

const QStringList &stepStatements(int version)
{
    static const QStringList step1{
        QStringLiteral("CREATE TABLE IF NOT EXISTS schema_version (version INTEGER NOT NULL)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS settings ("
                       "key TEXT PRIMARY KEY, value TEXT NOT NULL)"),
    };
    static const QStringList step2{
        QStringLiteral("CREATE TABLE preferences ("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "category TEXT NOT NULL CHECK (category <> ''),"
                       "key TEXT NOT NULL CHECK (key <> ''),"
                       "value TEXT NOT NULL,"
                       "confidence REAL NOT NULL DEFAULT 0 CHECK (confidence BETWEEN 0 AND 1),"
                       "updated_at INTEGER NOT NULL,"
                       "UNIQUE (category, key))"),
        QStringLiteral("CREATE TABLE behaviour_events ("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "occurred_at INTEGER NOT NULL,"
                       "kind TEXT NOT NULL CHECK (kind <> ''),"
                       "file_type TEXT NOT NULL DEFAULT '',"
                       "source_folder TEXT NOT NULL DEFAULT '',"
                       "destination_folder TEXT NOT NULL DEFAULT '',"
                       "detail TEXT NOT NULL DEFAULT '')"),
        QStringLiteral("CREATE INDEX idx_behaviour_events_time ON behaviour_events (occurred_at)"),
        QStringLiteral("CREATE TABLE file_patterns ("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "file_type TEXT NOT NULL CHECK (file_type <> ''),"
                       "source_folder TEXT NOT NULL CHECK (source_folder <> ''),"
                       "destination_folder TEXT NOT NULL CHECK (destination_folder <> ''),"
                       "occurrences INTEGER NOT NULL DEFAULT 1 CHECK (occurrences >= 1),"
                       "confidence REAL NOT NULL DEFAULT 0 CHECK (confidence BETWEEN 0 AND 1),"
                       "confirmed INTEGER NOT NULL DEFAULT 0 CHECK (confirmed IN (0, 1)),"
                       "last_seen INTEGER NOT NULL,"
                       "UNIQUE (file_type, source_folder, destination_folder))"),
        QStringLiteral("CREATE TABLE action_history ("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "created_at INTEGER NOT NULL,"
                       "kind TEXT NOT NULL CHECK (kind <> ''),"
                       "status TEXT NOT NULL CHECK (status IN "
                       "('proposed', 'completed', 'undone', 'failed', 'rejected')),"
                       "summary TEXT NOT NULL,"
                       "source_path TEXT NOT NULL DEFAULT '',"
                       "destination_path TEXT NOT NULL DEFAULT '',"
                       "completed_at INTEGER,"
                       "undone_at INTEGER)"),
        QStringLiteral("CREATE INDEX idx_action_history_time ON action_history (created_at)"),
        QStringLiteral("CREATE TABLE permissions ("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "action TEXT NOT NULL CHECK (action <> ''),"
                       "scope TEXT NOT NULL CHECK (scope <> ''),"
                       "granted_at INTEGER NOT NULL,"
                       "revoked_at INTEGER,"
                       "UNIQUE (action, scope))"),
    };
    static const QStringList step3{
        // PreferenceEngine verdicts per pattern.
        QStringLiteral("ALTER TABLE file_patterns ADD COLUMN accepts INTEGER NOT NULL DEFAULT 0 CHECK (accepts >= 0)"),
        QStringLiteral("ALTER TABLE file_patterns ADD COLUMN total INTEGER NOT NULL DEFAULT 0 CHECK (total >= 0)"),
        // Which pattern suggested a move, so undoing it counts as a correction.
        QStringLiteral("ALTER TABLE action_history ADD COLUMN pattern_id INTEGER"),
        QStringLiteral("CREATE TABLE gap_log ("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "kind TEXT NOT NULL CHECK (kind <> ''),"
                       "detail TEXT NOT NULL,"
                       "count INTEGER NOT NULL DEFAULT 1 CHECK (count >= 1),"
                       "first_seen INTEGER NOT NULL,"
                       "last_seen INTEGER NOT NULL,"
                       "UNIQUE (kind, detail))"),
    };
    static const QStringList none;
    switch (version) {
    case 1:
        return step1;
    case 2:
        return step2;
    case 3:
        return step3;
    default:
        return none;
    }
}

qint64 toSecs(const QDateTime &when)
{
    return (when.isValid() ? when : QDateTime::currentDateTimeUtc()).toSecsSinceEpoch();
}

// An unset QString binds as SQL NULL, which NOT NULL text columns reject.
// Bind it as an empty string instead.
QString text(const QString &s)
{
    return s.isNull() ? QStringLiteral("") : s;
}

QDateTime fromSecs(const QVariant &v)
{
    if (v.isNull()) {
        return {};
    }
    return QDateTime::fromSecsSinceEpoch(v.toLongLong(), QTimeZone::UTC);
}

bool validConfidence(double c)
{
    return std::isfinite(c) && c >= 0.0 && c <= 1.0;
}

} // namespace

// ---- lifetime -------------------------------------------------------------

Database::Database(const QString &connectionName)
    : m_connection(connectionName)
{
}

Database::~Database()
{
    close();
    if (QSqlDatabase::contains(m_connection)) {
        QSqlDatabase::removeDatabase(m_connection);
    }
}

QString Database::defaultPath()
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(folder).filePath(QStringLiteral("esheep.sqlite"));
}

void Database::fail(const QString &message)
{
    m_error = message;
    close();
}

bool Database::open(const QString &path)
{
    close();
    m_error.clear();

    const bool usingDefault = path.isEmpty();
    m_path = usingDefault ? defaultPath() : path;

    // Only the default location is created on demand. A caller-supplied path
    // must already have its folder.
    if (usingDefault && !QDir().mkpath(QFileInfo(m_path).absolutePath())) {
        fail(QStringLiteral("could not create the folder for %1").arg(m_path));
        return false;
    }

    QSqlDatabase db = QSqlDatabase::contains(m_connection)
                          ? QSqlDatabase::database(m_connection, false)
                          : QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connection);
    if (!db.isValid()) {
        fail(QStringLiteral("the QSQLITE driver is not available"));
        return false;
    }

    db.setDatabaseName(m_path);
    // The file worker uses a second connection; wait briefly for its writes
    // instead of failing at once.
    db.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000"));
    if (!db.open()) {
        fail(QStringLiteral("could not open %1: %2").arg(m_path, db.lastError().text()));
        return false;
    }

    return migrate();
}

void Database::close()
{
    if (QSqlDatabase::contains(m_connection)) {
        QSqlDatabase db = QSqlDatabase::database(m_connection, false);
        if (db.isOpen()) {
            db.close();
        }
    }
}

bool Database::isOpen() const
{
    return QSqlDatabase::contains(m_connection) && QSqlDatabase::database(m_connection, false).isOpen();
}

QSqlDatabase Database::handle() const
{
    return QSqlDatabase::database(m_connection, false);
}

bool Database::requireOpen()
{
    if (isOpen()) {
        return true;
    }
    m_error = QStringLiteral("the database is not open");
    return false;
}

bool Database::exec(QSqlQuery &query)
{
    if (query.exec()) {
        return true;
    }
    m_error = query.lastError().text();
    return false;
}

// ---- migrations -----------------------------------------------------------

int Database::storedSchemaVersion() const
{
    if (!isOpen()) {
        return -1;
    }
    QSqlQuery q(handle());
    if (!q.exec(QStringLiteral("SELECT COUNT(*) FROM sqlite_master "
                               "WHERE type = 'table' AND name = 'schema_version'"))
        || !q.next()) {
        return -1;
    }
    if (q.value(0).toInt() == 0) {
        return 0; // a new, empty database
    }
    if (!q.exec(QStringLiteral("SELECT MAX(version) FROM schema_version")) || !q.next()) {
        return -1;
    }
    // An empty schema_version table (never written by any release) counts as 0.
    return q.value(0).isNull() ? 0 : q.value(0).toInt();
}

bool Database::migrate()
{
    const int stored = storedSchemaVersion();
    if (stored < 0) {
        fail(QStringLiteral("could not read the schema version of %1").arg(m_path));
        return false;
    }
    if (stored > schemaVersion) {
        // Written by a newer build. Change nothing.
        fail(QStringLiteral("%1 uses schema version %2, but this build only understands up to %3")
                 .arg(m_path)
                 .arg(stored)
                 .arg(schemaVersion));
        return false;
    }
    for (int version = stored + 1; version <= schemaVersion; ++version) {
        if (!runStep(version)) {
            return false;
        }
    }
    return true;
}

bool Database::runStep(int version)
{
    QSqlDatabase db = handle();
    if (!db.transaction()) {
        fail(QStringLiteral("could not start migration %1: %2").arg(version).arg(db.lastError().text()));
        return false;
    }

    QSqlQuery q(db);
    for (const QString &statement : stepStatements(version)) {
        if (!q.exec(statement)) {
            const QString why = q.lastError().text();
            db.rollback();
            fail(QStringLiteral("migration %1 failed: %2").arg(version).arg(why));
            return false;
        }
    }

    QSqlQuery record(db);
    const bool recorded = record.exec(QStringLiteral("DELETE FROM schema_version"))
                          && record.prepare(QStringLiteral("INSERT INTO schema_version (version) VALUES (:v)"));
    if (recorded) {
        record.bindValue(QStringLiteral(":v"), version);
    }
    if (!recorded || !record.exec()) {
        const QString why = record.lastError().text();
        db.rollback();
        fail(QStringLiteral("could not record schema version %1: %2").arg(version).arg(why));
        return false;
    }

    if (!db.commit()) {
        const QString why = db.lastError().text();
        db.rollback();
        fail(QStringLiteral("could not commit migration %1: %2").arg(version).arg(why));
        return false;
    }
    return true;
}

// ---- settings -------------------------------------------------------------

QString Database::setting(const QString &key, bool *ok) const
{
    if (ok) {
        *ok = false;
    }
    if (!isOpen()) {
        return {};
    }

    QSqlQuery q(handle());
    q.prepare(QStringLiteral("SELECT value FROM settings WHERE key = :key"));
    q.bindValue(QStringLiteral(":key"), key);
    if (!q.exec() || !q.next()) {
        return {};
    }
    if (ok) {
        *ok = true;
    }
    return q.value(0).toString();
}

bool Database::setSetting(const QString &key, const QString &value)
{
    if (!requireOpen()) {
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO settings (key, value) VALUES (:key, :value)"));
    q.bindValue(QStringLiteral(":key"), key);
    q.bindValue(QStringLiteral(":value"), value);
    return exec(q);
}

// ---- preferences ----------------------------------------------------------

namespace {
Preference readPreference(const QSqlQuery &q)
{
    Preference p;
    p.id = q.value(0).toLongLong();
    p.category = q.value(1).toString();
    p.key = q.value(2).toString();
    p.value = q.value(3).toString();
    p.confidence = q.value(4).toDouble();
    p.updatedAt = fromSecs(q.value(5));
    return p;
}
const char *kPreferenceColumns = "id, category, key, value, confidence, updated_at";
} // namespace

qint64 Database::setPreference(const QString &category, const QString &key, const QString &value,
                               double confidence, const QDateTime &when)
{
    if (!requireOpen()) {
        return -1;
    }
    if (category.isEmpty() || key.isEmpty() || !validConfidence(confidence)) {
        m_error = QStringLiteral("a preference needs a category, a key and a confidence from 0 to 1");
        return -1;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral(
        "INSERT INTO preferences (category, key, value, confidence, updated_at) "
        "VALUES (:category, :key, :value, :confidence, :at) "
        "ON CONFLICT (category, key) DO UPDATE SET "
        "value = excluded.value, confidence = excluded.confidence, updated_at = excluded.updated_at"));
    q.bindValue(QStringLiteral(":category"), category);
    q.bindValue(QStringLiteral(":key"), key);
    q.bindValue(QStringLiteral(":value"), text(value));
    q.bindValue(QStringLiteral(":confidence"), confidence);
    q.bindValue(QStringLiteral(":at"), toSecs(when));
    if (!exec(q)) {
        return -1;
    }
    const std::optional<Preference> stored = preference(category, key);
    return stored ? stored->id : -1;
}

std::optional<Preference> Database::preference(const QString &category, const QString &key) const
{
    if (!isOpen()) {
        return std::nullopt;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("SELECT %1 FROM preferences WHERE category = :category AND key = :key")
                  .arg(QLatin1String(kPreferenceColumns)));
    q.bindValue(QStringLiteral(":category"), category);
    q.bindValue(QStringLiteral(":key"), key);
    if (!q.exec() || !q.next()) {
        return std::nullopt;
    }
    return readPreference(q);
}

QList<Preference> Database::preferences(const QString &category) const
{
    QList<Preference> out;
    if (!isOpen()) {
        return out;
    }
    QSqlQuery q(handle());
    if (category.isEmpty()) {
        q.prepare(QStringLiteral("SELECT %1 FROM preferences ORDER BY category, key")
                      .arg(QLatin1String(kPreferenceColumns)));
    } else {
        q.prepare(QStringLiteral("SELECT %1 FROM preferences WHERE category = :category ORDER BY key")
                      .arg(QLatin1String(kPreferenceColumns)));
        q.bindValue(QStringLiteral(":category"), category);
    }
    if (q.exec()) {
        while (q.next()) {
            out.append(readPreference(q));
        }
    }
    return out;
}

bool Database::removePreference(const QString &category, const QString &key)
{
    if (!requireOpen()) {
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("DELETE FROM preferences WHERE category = :category AND key = :key"));
    q.bindValue(QStringLiteral(":category"), category);
    q.bindValue(QStringLiteral(":key"), key);
    return exec(q) && q.numRowsAffected() > 0;
}

bool Database::clearPreferences()
{
    if (!requireOpen()) {
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("DELETE FROM preferences"));
    return exec(q);
}

// ---- behaviour events -----------------------------------------------------

namespace {
BehaviourEvent readEvent(const QSqlQuery &q)
{
    BehaviourEvent e;
    e.id = q.value(0).toLongLong();
    e.occurredAt = fromSecs(q.value(1));
    e.kind = q.value(2).toString();
    e.fileType = q.value(3).toString();
    e.sourceFolder = q.value(4).toString();
    e.destinationFolder = q.value(5).toString();
    e.detail = q.value(6).toString();
    return e;
}
const char *kEventColumns = "id, occurred_at, kind, file_type, source_folder, destination_folder, detail";
} // namespace

qint64 Database::addEvent(const BehaviourEvent &event)
{
    if (!requireOpen()) {
        return -1;
    }
    if (event.kind.isEmpty()) {
        m_error = QStringLiteral("an event needs a kind");
        return -1;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral(
        "INSERT INTO behaviour_events (occurred_at, kind, file_type, source_folder, destination_folder, detail) "
        "VALUES (:at, :kind, :type, :source, :destination, :detail)"));
    q.bindValue(QStringLiteral(":at"), toSecs(event.occurredAt));
    q.bindValue(QStringLiteral(":kind"), event.kind);
    q.bindValue(QStringLiteral(":type"), text(event.fileType));
    q.bindValue(QStringLiteral(":source"), text(event.sourceFolder));
    q.bindValue(QStringLiteral(":destination"), text(event.destinationFolder));
    q.bindValue(QStringLiteral(":detail"), text(event.detail));
    if (!exec(q)) {
        return -1;
    }
    return q.lastInsertId().toLongLong();
}

std::optional<BehaviourEvent> Database::event(qint64 id) const
{
    if (!isOpen()) {
        return std::nullopt;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("SELECT %1 FROM behaviour_events WHERE id = :id").arg(QLatin1String(kEventColumns)));
    q.bindValue(QStringLiteral(":id"), id);
    if (!q.exec() || !q.next()) {
        return std::nullopt;
    }
    return readEvent(q);
}

QList<BehaviourEvent> Database::events(int limit, const QDateTime &since) const
{
    QList<BehaviourEvent> out;
    if (!isOpen()) {
        return out;
    }
    QSqlQuery q(handle());
    // LIMIT -1 means no limit in SQLite.
    q.prepare(QStringLiteral("SELECT %1 FROM behaviour_events WHERE occurred_at >= :since "
                             "ORDER BY occurred_at DESC, id DESC LIMIT :limit")
                  .arg(QLatin1String(kEventColumns)));
    q.bindValue(QStringLiteral(":since"), since.isValid() ? since.toSecsSinceEpoch() : std::numeric_limits<qint64>::min());
    q.bindValue(QStringLiteral(":limit"), limit > 0 ? limit : -1);
    if (q.exec()) {
        while (q.next()) {
            out.append(readEvent(q));
        }
    }
    return out;
}

bool Database::removeEvent(qint64 id)
{
    if (!requireOpen()) {
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("DELETE FROM behaviour_events WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    return exec(q) && q.numRowsAffected() > 0;
}

bool Database::clearEvents()
{
    if (!requireOpen()) {
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("DELETE FROM behaviour_events"));
    return exec(q);
}

// ---- file patterns --------------------------------------------------------

namespace {
FilePattern readPattern(const QSqlQuery &q)
{
    FilePattern p;
    p.id = q.value(0).toLongLong();
    p.fileType = q.value(1).toString();
    p.sourceFolder = q.value(2).toString();
    p.destinationFolder = q.value(3).toString();
    p.occurrences = q.value(4).toInt();
    p.confidence = q.value(5).toDouble();
    p.confirmed = q.value(6).toInt() != 0;
    p.lastSeen = fromSecs(q.value(7));
    p.accepts = q.value(8).toInt();
    p.total = q.value(9).toInt();
    return p;
}
const char *kPatternColumns =
    "id, file_type, source_folder, destination_folder, occurrences, confidence, confirmed, last_seen, accepts, total";
} // namespace

qint64 Database::recordPattern(const QString &fileType, const QString &sourceFolder,
                               const QString &destinationFolder, const QDateTime &when)
{
    if (!requireOpen()) {
        return -1;
    }
    if (fileType.isEmpty() || sourceFolder.isEmpty() || destinationFolder.isEmpty()) {
        m_error = QStringLiteral("a pattern needs a file type, a source folder and a destination folder");
        return -1;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral(
        "INSERT INTO file_patterns (file_type, source_folder, destination_folder, last_seen) "
        "VALUES (:type, :source, :destination, :at) "
        "ON CONFLICT (file_type, source_folder, destination_folder) DO UPDATE SET "
        "occurrences = occurrences + 1, last_seen = excluded.last_seen"));
    q.bindValue(QStringLiteral(":type"), fileType);
    q.bindValue(QStringLiteral(":source"), sourceFolder);
    q.bindValue(QStringLiteral(":destination"), destinationFolder);
    q.bindValue(QStringLiteral(":at"), toSecs(when));
    if (!exec(q)) {
        return -1;
    }
    QSqlQuery find(handle());
    find.prepare(QStringLiteral("SELECT id FROM file_patterns WHERE file_type = :type "
                                "AND source_folder = :source AND destination_folder = :destination"));
    find.bindValue(QStringLiteral(":type"), fileType);
    find.bindValue(QStringLiteral(":source"), sourceFolder);
    find.bindValue(QStringLiteral(":destination"), destinationFolder);
    if (!exec(find) || !find.next()) {
        return -1;
    }
    return find.value(0).toLongLong();
}

std::optional<FilePattern> Database::pattern(qint64 id) const
{
    if (!isOpen()) {
        return std::nullopt;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("SELECT %1 FROM file_patterns WHERE id = :id").arg(QLatin1String(kPatternColumns)));
    q.bindValue(QStringLiteral(":id"), id);
    if (!q.exec() || !q.next()) {
        return std::nullopt;
    }
    return readPattern(q);
}

QList<FilePattern> Database::patterns() const
{
    QList<FilePattern> out;
    if (!isOpen()) {
        return out;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("SELECT %1 FROM file_patterns ORDER BY occurrences DESC, id")
                  .arg(QLatin1String(kPatternColumns)));
    if (q.exec()) {
        while (q.next()) {
            out.append(readPattern(q));
        }
    }
    return out;
}

bool Database::updatePattern(qint64 id, double confidence, bool confirmed)
{
    if (!requireOpen()) {
        return false;
    }
    if (!validConfidence(confidence)) {
        m_error = QStringLiteral("confidence must be from 0 to 1");
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("UPDATE file_patterns SET confidence = :confidence, confirmed = :confirmed "
                             "WHERE id = :id"));
    q.bindValue(QStringLiteral(":confidence"), confidence);
    q.bindValue(QStringLiteral(":confirmed"), confirmed ? 1 : 0);
    q.bindValue(QStringLiteral(":id"), id);
    return exec(q) && q.numRowsAffected() > 0;
}

bool Database::updatePatternRule(qint64 id, const QString &fileType, const QString &destinationFolder)
{
    if (!requireOpen()) {
        return false;
    }
    if (fileType.isEmpty() || destinationFolder.isEmpty()) {
        m_error = QStringLiteral("a pattern needs a file type and a destination folder");
        return false;
    }
    // Only these two columns change; the counts and the confirmed flag stay.
    // A rule that would duplicate another pattern fails on the UNIQUE index.
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("UPDATE file_patterns SET file_type = :type, destination_folder = :destination "
                             "WHERE id = :id"));
    q.bindValue(QStringLiteral(":type"), fileType);
    q.bindValue(QStringLiteral(":destination"), destinationFolder);
    q.bindValue(QStringLiteral(":id"), id);
    if (!exec(q)) {
        if (m_error.contains(QStringLiteral("UNIQUE"), Qt::CaseInsensitive)) {
            m_error = QStringLiteral("another pattern already sends that type from there to that folder");
        }
        return false;
    }
    if (q.numRowsAffected() != 1) {
        m_error = QStringLiteral("pattern %1 does not exist").arg(id);
        return false;
    }
    return true;
}

bool Database::addPatternVerdict(qint64 id, bool accepted, double newScore)
{
    if (!requireOpen()) {
        return false;
    }
    if (!validConfidence(newScore)) {
        m_error = QStringLiteral("score must be from 0 to 1");
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("UPDATE file_patterns SET accepts = accepts + :inc, total = total + 1, "
                             "confidence = :score WHERE id = :id"));
    q.bindValue(QStringLiteral(":inc"), accepted ? 1 : 0);
    q.bindValue(QStringLiteral(":score"), newScore);
    q.bindValue(QStringLiteral(":id"), id);
    return exec(q) && q.numRowsAffected() > 0;
}

bool Database::removePattern(qint64 id)
{
    if (!requireOpen()) {
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("DELETE FROM file_patterns WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    return exec(q) && q.numRowsAffected() > 0;
}

bool Database::clearPatterns()
{
    if (!requireOpen()) {
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("DELETE FROM file_patterns"));
    return exec(q);
}

// ---- action history -------------------------------------------------------

QString Database::statusName(ActionStatus status)
{
    switch (status) {
    case ActionStatus::Proposed:
        return QStringLiteral("proposed");
    case ActionStatus::Completed:
        return QStringLiteral("completed");
    case ActionStatus::Undone:
        return QStringLiteral("undone");
    case ActionStatus::Failed:
        return QStringLiteral("failed");
    case ActionStatus::Rejected:
        return QStringLiteral("rejected");
    }
    return {};
}

std::optional<ActionStatus> Database::statusFromName(const QString &name)
{
    for (ActionStatus s : {ActionStatus::Proposed, ActionStatus::Completed, ActionStatus::Undone,
                           ActionStatus::Failed, ActionStatus::Rejected}) {
        if (statusName(s) == name) {
            return s;
        }
    }
    return std::nullopt;
}

namespace {
const char *kMoveKind = "move";
const char *kActionColumns =
    "id, created_at, kind, status, summary, source_path, destination_path, completed_at, undone_at, pattern_id";

std::optional<ActionRecord> readAction(const QSqlQuery &q)
{
    const std::optional<ActionStatus> status = Database::statusFromName(q.value(3).toString());
    if (!status) {
        return std::nullopt; // cannot happen: the CHECK constraint forbids it
    }
    ActionRecord a;
    a.id = q.value(0).toLongLong();
    a.createdAt = fromSecs(q.value(1));
    a.kind = q.value(2).toString();
    a.status = *status;
    a.summary = q.value(4).toString();
    a.sourcePath = q.value(5).toString();
    a.destinationPath = q.value(6).toString();
    a.completedAt = fromSecs(q.value(7));
    a.undoneAt = fromSecs(q.value(8));
    a.patternId = q.value(9).isNull() ? -1 : q.value(9).toLongLong();
    return a;
}
} // namespace

qint64 Database::recordMove(const QString &summary, const QString &sourcePath,
                            const QString &destinationPath, ActionStatus status, const QDateTime &when,
                            qint64 patternId)
{
    if (!requireOpen()) {
        return -1;
    }
    if (sourcePath.isEmpty() || destinationPath.isEmpty()) {
        m_error = QStringLiteral("a move needs both its original path and its new path");
        return -1;
    }
    if (status == ActionStatus::Undone) {
        m_error = QStringLiteral("a move cannot be recorded as already undone");
        return -1;
    }
    const qint64 at = toSecs(when);
    QSqlQuery q(handle());
    q.prepare(QStringLiteral(
        "INSERT INTO action_history (created_at, kind, status, summary, source_path, destination_path, completed_at, "
        "pattern_id) VALUES (:at, :kind, :status, :summary, :source, :destination, :completed, :pattern)"));
    q.bindValue(QStringLiteral(":pattern"),
                patternId > 0 ? QVariant(patternId) : QVariant(QMetaType(QMetaType::LongLong)));
    q.bindValue(QStringLiteral(":at"), at);
    q.bindValue(QStringLiteral(":kind"), QString::fromLatin1(kMoveKind));
    q.bindValue(QStringLiteral(":status"), statusName(status));
    q.bindValue(QStringLiteral(":summary"), text(summary));
    q.bindValue(QStringLiteral(":source"), sourcePath);
    q.bindValue(QStringLiteral(":destination"), destinationPath);
    q.bindValue(QStringLiteral(":completed"),
                status == ActionStatus::Completed ? QVariant(at) : QVariant(QMetaType(QMetaType::LongLong)));
    if (!exec(q)) {
        return -1;
    }
    return q.lastInsertId().toLongLong();
}

std::optional<ActionRecord> Database::action(qint64 id) const
{
    if (!isOpen()) {
        return std::nullopt;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("SELECT %1 FROM action_history WHERE id = :id").arg(QLatin1String(kActionColumns)));
    q.bindValue(QStringLiteral(":id"), id);
    if (!q.exec() || !q.next()) {
        return std::nullopt;
    }
    return readAction(q);
}

QList<ActionRecord> Database::actions(int limit) const
{
    QList<ActionRecord> out;
    if (!isOpen()) {
        return out;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("SELECT %1 FROM action_history ORDER BY created_at DESC, id DESC LIMIT :limit")
                  .arg(QLatin1String(kActionColumns)));
    q.bindValue(QStringLiteral(":limit"), limit > 0 ? limit : -1);
    if (q.exec()) {
        while (q.next()) {
            if (const std::optional<ActionRecord> a = readAction(q)) {
                out.append(*a);
            }
        }
    }
    return out;
}

bool Database::setActionStatus(qint64 id, ActionStatus status, const QDateTime &when)
{
    if (!requireOpen()) {
        return false;
    }
    if (status != ActionStatus::Completed && status != ActionStatus::Failed
        && status != ActionStatus::Rejected) {
        m_error = QStringLiteral("a proposed action can only become completed, failed or rejected");
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("UPDATE action_history SET status = :status, completed_at = :completed "
                             "WHERE id = :id AND status = 'proposed'"));
    q.bindValue(QStringLiteral(":status"), statusName(status));
    q.bindValue(QStringLiteral(":completed"),
                status == ActionStatus::Completed ? QVariant(toSecs(when))
                                                  : QVariant(QMetaType(QMetaType::LongLong)));
    q.bindValue(QStringLiteral(":id"), id);
    if (!exec(q)) {
        return false;
    }
    if (q.numRowsAffected() != 1) {
        m_error = QStringLiteral("action %1 is not a proposed action").arg(id);
        return false;
    }
    return true;
}

std::optional<UndoMove> Database::undoMove(qint64 id) const
{
    const std::optional<ActionRecord> a = action(id);
    if (!a || a->kind != QLatin1String(kMoveKind) || a->status != ActionStatus::Completed
        || a->sourcePath.isEmpty() || a->destinationPath.isEmpty()) {
        return std::nullopt;
    }
    return UndoMove{a->id, a->destinationPath, a->sourcePath};
}

bool Database::setActionPattern(qint64 actionId, qint64 patternId)
{
    if (!requireOpen()) {
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("UPDATE action_history SET pattern_id = :pid WHERE id = :id "
                             "AND EXISTS (SELECT 1 FROM file_patterns WHERE id = :pid2)"));
    q.bindValue(QStringLiteral(":pid"), patternId);
    q.bindValue(QStringLiteral(":id"), actionId);
    q.bindValue(QStringLiteral(":pid2"), patternId);
    return exec(q) && q.numRowsAffected() == 1;
}

bool Database::markUndone(qint64 id, const QDateTime &when)
{
    if (!requireOpen()) {
        return false;
    }
    // One statement, so only a completed move changes and a second call
    // finds nothing to change.
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("UPDATE action_history SET status = 'undone', undone_at = :at "
                             "WHERE id = :id AND kind = :kind AND status = 'completed' "
                             "AND source_path <> '' AND destination_path <> ''"));
    q.bindValue(QStringLiteral(":at"), toSecs(when));
    q.bindValue(QStringLiteral(":id"), id);
    q.bindValue(QStringLiteral(":kind"), QString::fromLatin1(kMoveKind));
    if (!exec(q)) {
        return false;
    }
    if (q.numRowsAffected() != 1) {
        m_error = QStringLiteral("action %1 is not a completed move").arg(id);
        return false;
    }
    return true;
}

bool Database::removeAction(qint64 id)
{
    if (!requireOpen()) {
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("DELETE FROM action_history WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    return exec(q) && q.numRowsAffected() > 0;
}

// ---- gap log --------------------------------------------------------------

bool Database::noteGap(const QString &kind, const QString &detail, const QDateTime &when)
{
    if (!requireOpen()) {
        return false;
    }
    if (kind.isEmpty()) {
        m_error = QStringLiteral("a gap needs a kind");
        return false;
    }
    const qint64 at = toSecs(when);
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("INSERT INTO gap_log (kind, detail, first_seen, last_seen) VALUES (:kind, :detail, :at, :at) "
                             "ON CONFLICT (kind, detail) DO UPDATE SET count = count + 1, last_seen = excluded.last_seen"));
    q.bindValue(QStringLiteral(":kind"), kind);
    q.bindValue(QStringLiteral(":detail"), text(detail));
    q.bindValue(QStringLiteral(":at"), at);
    return exec(q);
}

QList<GapEntry> Database::gaps(int limit) const
{
    QList<GapEntry> out;
    if (!isOpen()) {
        return out;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("SELECT id, kind, detail, count, first_seen, last_seen FROM gap_log "
                             "ORDER BY last_seen DESC, id DESC LIMIT :limit"));
    q.bindValue(QStringLiteral(":limit"), limit > 0 ? limit : -1);
    if (q.exec()) {
        while (q.next()) {
            GapEntry g;
            g.id = q.value(0).toLongLong();
            g.kind = q.value(1).toString();
            g.detail = q.value(2).toString();
            g.count = q.value(3).toInt();
            g.firstSeen = fromSecs(q.value(4));
            g.lastSeen = fromSecs(q.value(5));
            out.append(g);
        }
    }
    return out;
}

bool Database::clearGaps()
{
    if (!requireOpen()) {
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("DELETE FROM gap_log"));
    return exec(q);
}

// ---- keyword search -------------------------------------------------------

QList<SearchHit> Database::search(const QString &query, int limit) const
{
    QList<SearchHit> out;
    const QStringList words = query.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (!isOpen() || words.isEmpty() || limit <= 0) {
        return out;
    }
    // Each keyword becomes a bound LIKE pattern; %, _ and the escape character
    // itself are escaped so they match literally.
    QStringList patterns;
    for (QString w : words.mid(0, 8)) {
        w.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
        w.replace(QLatin1Char('%'), QStringLiteral("\\%"));
        w.replace(QLatin1Char('_'), QStringLiteral("\\_"));
        patterns << QLatin1Char('%') + w + QLatin1Char('%');
    }
    struct Source {
        const char *kind;
        const char *select; // id, text, time
        const char *haystack;
        const char *table;
        const char *order;
    };
    static const Source sources[] = {
        {"activity", "id, summary, created_at", "summary || ' ' || source_path || ' ' || destination_path",
         "action_history", "created_at DESC, id DESC"},
        {"pattern", "id, file_type || ': ' || source_folder || ' -> ' || destination_folder, last_seen",
         "file_type || ' ' || source_folder || ' ' || destination_folder", "file_patterns", "last_seen DESC, id DESC"},
        {"preference", "id, category || ' ' || key || ' = ' || value, updated_at", "category || ' ' || key || ' ' || value",
         "preferences", "updated_at DESC, id DESC"},
        {"gap", "id, kind || ': ' || detail, last_seen", "kind || ' ' || detail", "gap_log", "last_seen DESC, id DESC"},
    };
    for (const Source &s : sources) {
        QString where;
        for (int i = 0; i < patterns.size(); ++i) {
            where += (i ? QStringLiteral(" AND ") : QString())
                     + QStringLiteral("(%1) LIKE :w%2 ESCAPE '\\'").arg(QLatin1String(s.haystack)).arg(i);
        }
        QSqlQuery q(handle());
        q.prepare(QStringLiteral("SELECT %1 FROM %2 WHERE %3 ORDER BY %4 LIMIT :limit")
                      .arg(QLatin1String(s.select), QLatin1String(s.table), where, QLatin1String(s.order)));
        for (int i = 0; i < patterns.size(); ++i) {
            q.bindValue(QStringLiteral(":w%1").arg(i), patterns[i]);
        }
        q.bindValue(QStringLiteral(":limit"), limit - int(out.size()));
        if (q.exec()) {
            while (q.next()) {
                out.append(SearchHit{QString::fromLatin1(s.kind), q.value(0).toLongLong(), q.value(1).toString(),
                                     fromSecs(q.value(2))});
            }
        }
        if (out.size() >= limit) {
            break;
        }
    }
    return out;
}

// ---- permissions ----------------------------------------------------------

qint64 Database::grantPermission(Action action, const QString &scope, const QDateTime &when)
{
    if (!requireOpen()) {
        return -1;
    }
    const QString name = PermissionPolicy::actionName(action);
    if (name.isEmpty() || scope.isEmpty()) {
        m_error = QStringLiteral("a permission needs a known action and a scope");
        return -1;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral(
        "INSERT INTO permissions (action, scope, granted_at) VALUES (:action, :scope, :at) "
        "ON CONFLICT (action, scope) DO UPDATE SET granted_at = excluded.granted_at, revoked_at = NULL"));
    q.bindValue(QStringLiteral(":action"), name);
    q.bindValue(QStringLiteral(":scope"), scope);
    q.bindValue(QStringLiteral(":at"), toSecs(when));
    if (!exec(q)) {
        return -1;
    }
    QSqlQuery find(handle());
    find.prepare(QStringLiteral("SELECT id FROM permissions WHERE action = :action AND scope = :scope"));
    find.bindValue(QStringLiteral(":action"), name);
    find.bindValue(QStringLiteral(":scope"), scope);
    if (!exec(find) || !find.next()) {
        return -1;
    }
    return find.value(0).toLongLong();
}

bool Database::isAuthorised(Action action, const QString &scope) const
{
    const QString name = PermissionPolicy::actionName(action);
    if (!isOpen() || name.isEmpty() || scope.isEmpty()) {
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("SELECT COUNT(*) FROM permissions "
                             "WHERE action = :action AND scope = :scope AND revoked_at IS NULL"));
    q.bindValue(QStringLiteral(":action"), name);
    q.bindValue(QStringLiteral(":scope"), scope);
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}

QList<PermissionGrant> Database::permissions() const
{
    QList<PermissionGrant> out;
    if (!isOpen()) {
        return out;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("SELECT id, action, scope, granted_at, revoked_at FROM permissions ORDER BY id"));
    if (!q.exec()) {
        return out;
    }
    while (q.next()) {
        bool known = false;
        const Action action = PermissionPolicy::actionFromName(q.value(1).toString(), &known);
        if (!known) {
            continue; // a name this build does not know: never treat it as a grant
        }
        PermissionGrant g;
        g.id = q.value(0).toLongLong();
        g.action = action;
        g.scope = q.value(2).toString();
        g.grantedAt = fromSecs(q.value(3));
        g.revokedAt = fromSecs(q.value(4));
        out.append(g);
    }
    return out;
}

bool Database::revokePermission(Action action, const QString &scope, const QDateTime &when)
{
    if (!requireOpen()) {
        return false;
    }
    const QString name = PermissionPolicy::actionName(action);
    if (name.isEmpty()) {
        m_error = QStringLiteral("unknown action");
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("UPDATE permissions SET revoked_at = :at "
                             "WHERE action = :action AND scope = :scope AND revoked_at IS NULL"));
    q.bindValue(QStringLiteral(":at"), toSecs(when));
    q.bindValue(QStringLiteral(":action"), name);
    q.bindValue(QStringLiteral(":scope"), scope);
    return exec(q) && q.numRowsAffected() > 0;
}

bool Database::removePermission(qint64 id)
{
    if (!requireOpen()) {
        return false;
    }
    QSqlQuery q(handle());
    q.prepare(QStringLiteral("DELETE FROM permissions WHERE id = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    return exec(q) && q.numRowsAffected() > 0;
}

} // namespace esheep
