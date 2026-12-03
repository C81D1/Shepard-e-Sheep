// Schema migrations: fresh databases, the Phase 1 -> Phase 2 upgrade,
// reopening, and refusing a database from a newer build.
#include "memory/Database.h"

#include <QCryptographicHash>
#include <QFile>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStringList>
#include <QTemporaryDir>
#include <QtTest>

using esheep::Database;

namespace {

// Builds a database file directly with SQL, outside the Database class.
bool makeRawDatabase(const QString &path, const QStringList &statements)
{
    bool ok = true;
    {
        QSqlDatabase raw = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("raw"));
        raw.setDatabaseName(path);
        ok = raw.open();
        QSqlQuery q(raw);
        for (const QString &s : statements) {
            ok = ok && q.exec(s);
        }
        raw.close();
    }
    QSqlDatabase::removeDatabase(QStringLiteral("raw"));
    return ok;
}

QStringList tablesIn(const Database &db)
{
    QStringList tables;
    QSqlQuery q(db.handle());
    q.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type = 'table' "
                          "AND name NOT LIKE 'sqlite_%' ORDER BY name"));
    while (q.next()) {
        tables << q.value(0).toString();
    }
    return tables;
}

int versionRows(const Database &db)
{
    QSqlQuery q(db.handle());
    q.exec(QStringLiteral("SELECT COUNT(*) FROM schema_version"));
    return q.next() ? q.value(0).toInt() : -1;
}

QByteArray fileHash(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QCryptographicHash::hash(f.readAll(), QCryptographicHash::Sha256);
}

const QStringList kCurrentTables{
    QStringLiteral("action_history"), QStringLiteral("behaviour_events"), QStringLiteral("file_patterns"),
    QStringLiteral("gap_log"), QStringLiteral("permissions"), QStringLiteral("preferences"), QStringLiteral("schema_version"),
    QStringLiteral("settings"),
};

} // namespace

class MigrationsTest : public QObject
{
    Q_OBJECT

private slots:
    void freshDatabaseIsCurrent();
    void upgradesPhase1Database();
    void upgradesPhase2DatabaseKeepingData();
    void reopeningChangesNothing();
    void refusesNewerDatabase();

private:
    QTemporaryDir m_dir;
};

void MigrationsTest::freshDatabaseIsCurrent()
{
    QVERIFY(m_dir.isValid());
    Database db(QStringLiteral("m_fresh"));
    QVERIFY2(db.open(m_dir.filePath(QStringLiteral("fresh.sqlite"))), qPrintable(db.lastError()));
    QCOMPARE(Database::schemaVersion, 3);
    QCOMPARE(db.storedSchemaVersion(), 3);
    QCOMPARE(versionRows(db), 1);
    QCOMPARE(tablesIn(db), kCurrentTables);
}

void MigrationsTest::upgradesPhase1Database()
{
    // Exactly what Phase 1 wrote: version 1, settings only, with a saved level.
    const QString path = m_dir.filePath(QStringLiteral("phase1.sqlite"));
    QVERIFY(makeRawDatabase(path, {
        QStringLiteral("CREATE TABLE schema_version (version INTEGER NOT NULL)"),
        QStringLiteral("INSERT INTO schema_version (version) VALUES (1)"),
        QStringLiteral("CREATE TABLE settings (key TEXT PRIMARY KEY, value TEXT NOT NULL)"),
        QStringLiteral("INSERT INTO settings (key, value) VALUES ('permission_level', 'approve')"),
        QStringLiteral("INSERT INTO settings (key, value) VALUES ('name', 'Shepard')"),
    }));

    Database db(QStringLiteral("m_upgrade"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.storedSchemaVersion(), 3);
    QCOMPARE(versionRows(db), 1);
    QCOMPARE(tablesIn(db), kCurrentTables);

    bool ok = false;
    QCOMPARE(db.setting(QStringLiteral("permission_level"), &ok), QStringLiteral("approve"));
    QVERIFY(ok);
    QCOMPARE(db.setting(QStringLiteral("name"), &ok), QStringLiteral("Shepard"));
    QVERIFY(ok);

    // The new tables work after the upgrade.
    QVERIFY(db.setPreference(QStringLiteral("destination"), QStringLiteral("pdf"), QStringLiteral("Documents"), 0.5) > 0);
    QVERIFY(db.recordMove(QStringLiteral("m"), QStringLiteral("a"), QStringLiteral("b")) > 0);
}

void MigrationsTest::upgradesPhase2DatabaseKeepingData()
{
    // The two Phase 2 tables that step 3 changes, with one row each.
    const QString path = m_dir.filePath(QStringLiteral("phase2.sqlite"));
    QVERIFY(makeRawDatabase(path, {
        QStringLiteral("CREATE TABLE schema_version (version INTEGER NOT NULL)"),
        QStringLiteral("INSERT INTO schema_version (version) VALUES (2)"),
        QStringLiteral("CREATE TABLE settings (key TEXT PRIMARY KEY, value TEXT NOT NULL)"),
        QStringLiteral("CREATE TABLE file_patterns (id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "file_type TEXT NOT NULL CHECK (file_type <> ''),"
                       "source_folder TEXT NOT NULL CHECK (source_folder <> ''),"
                       "destination_folder TEXT NOT NULL CHECK (destination_folder <> ''),"
                       "occurrences INTEGER NOT NULL DEFAULT 1 CHECK (occurrences >= 1),"
                       "confidence REAL NOT NULL DEFAULT 0 CHECK (confidence BETWEEN 0 AND 1),"
                       "confirmed INTEGER NOT NULL DEFAULT 0 CHECK (confirmed IN (0, 1)),"
                       "last_seen INTEGER NOT NULL,"
                       "UNIQUE (file_type, source_folder, destination_folder))"),
        QStringLiteral("INSERT INTO file_patterns (file_type, source_folder, destination_folder, occurrences, "
                       "confidence, confirmed, last_seen) VALUES ('pdf', 'a', 'b', 4, 0.25, 1, 1000)"),
        QStringLiteral("CREATE TABLE action_history (id INTEGER PRIMARY KEY AUTOINCREMENT,"
                       "created_at INTEGER NOT NULL, kind TEXT NOT NULL CHECK (kind <> ''),"
                       "status TEXT NOT NULL CHECK (status IN "
                       "('proposed', 'completed', 'undone', 'failed', 'rejected')),"
                       "summary TEXT NOT NULL, source_path TEXT NOT NULL DEFAULT '',"
                       "destination_path TEXT NOT NULL DEFAULT '', completed_at INTEGER, undone_at INTEGER)"),
        QStringLiteral("INSERT INTO action_history (created_at, kind, status, summary, source_path, "
                       "destination_path, completed_at) VALUES (1000, 'move', 'completed', 'Moved x', 'a/x', 'b/x', 1000)"),
    }));

    Database db(QStringLiteral("m_upgrade2"));
    QVERIFY2(db.open(path), qPrintable(db.lastError()));
    QCOMPARE(db.storedSchemaVersion(), 3);
    QCOMPARE(versionRows(db), 1);

    const QList<esheep::FilePattern> patterns = db.patterns();
    QCOMPARE(patterns.size(), 1);
    QCOMPARE(patterns.first().occurrences, 4);
    QCOMPARE(patterns.first().confidence, 0.25);
    QVERIFY(patterns.first().confirmed);
    QCOMPARE(patterns.first().accepts, 0);
    QCOMPARE(patterns.first().total, 0);

    const QList<esheep::ActionRecord> actions = db.actions();
    QCOMPARE(actions.size(), 1);
    QCOMPARE(actions.first().patternId, qint64(-1));
    QVERIFY(db.undoMove(actions.first().id).has_value());

    QVERIFY(db.noteGap(QStringLiteral("no_rule"), QStringLiteral(".pdf in a")));
    QCOMPARE(db.gaps().size(), 1);
}

void MigrationsTest::reopeningChangesNothing()
{
    const QString path = m_dir.filePath(QStringLiteral("reopen.sqlite"));
    {
        Database db(QStringLiteral("m_reopen_a"));
        QVERIFY(db.open(path));
        QVERIFY(db.setSetting(QStringLiteral("k"), QStringLiteral("v")));
        QVERIFY(db.recordPattern(QStringLiteral("pdf"), QStringLiteral("a"), QStringLiteral("b")) > 0);
    }
    const QByteArray before = fileHash(path);
    QVERIFY(!before.isEmpty());
    {
        Database db(QStringLiteral("m_reopen_b"));
        QVERIFY2(db.open(path), qPrintable(db.lastError()));
        QCOMPARE(db.storedSchemaVersion(), 3);
        QCOMPARE(versionRows(db), 1);
        QCOMPARE(db.patterns().size(), 1);
    }
    QCOMPARE(fileHash(path), before); // no migration ran, nothing was written
}

void MigrationsTest::refusesNewerDatabase()
{
    const QString path = m_dir.filePath(QStringLiteral("future.sqlite"));
    QVERIFY(makeRawDatabase(path, {
        QStringLiteral("CREATE TABLE schema_version (version INTEGER NOT NULL)"),
        QStringLiteral("INSERT INTO schema_version (version) VALUES (99)"),
        QStringLiteral("CREATE TABLE settings (key TEXT PRIMARY KEY, value TEXT NOT NULL)"),
        QStringLiteral("CREATE TABLE something_new (x INTEGER)"),
    }));
    const QByteArray before = fileHash(path);

    Database db(QStringLiteral("m_future"));
    QVERIFY(!db.open(path));
    QVERIFY(!db.isOpen());
    QVERIFY2(db.lastError().contains(QStringLiteral("99")), qPrintable(db.lastError()));
    QCOMPARE(fileHash(path), before); // left exactly as it was
}

QTEST_GUILESS_MAIN(MigrationsTest)
#include "tst_migrations.moc"
