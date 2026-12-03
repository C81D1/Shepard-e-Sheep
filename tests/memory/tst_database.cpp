// Database: opens a temporary SQLite file and runs real queries.
#include "memory/Database.h"

#include <QSqlQuery>
#include <QStringList>
#include <QTemporaryDir>
#include <QtTest>

using esheep::Database;

class DatabaseTest : public QObject
{
    Q_OBJECT

private slots:
    void opensAndRunsAQuery();
    void createsTheSchemaTables();
    void recordsSchemaVersionOnce();
    void settingsRoundTrip();
    void missingSettingIsReported();
    void unopenablePathFailsCleanly();
    void settingsNeedAnOpenDatabase();

private:
    QTemporaryDir m_dir;
};

void DatabaseTest::opensAndRunsAQuery()
{
    QVERIFY(m_dir.isValid());
    Database db(QStringLiteral("t_query"));
    QVERIFY2(db.open(m_dir.filePath(QStringLiteral("query.sqlite"))), qPrintable(db.lastError()));
    QVERIFY(db.isOpen());

    {
        QSqlQuery q(db.handle());
        QVERIFY(q.exec(QStringLiteral("CREATE TABLE sample (id INTEGER PRIMARY KEY, name TEXT)")));

        QVERIFY(q.prepare(QStringLiteral("INSERT INTO sample (name) VALUES (:name)")));
        q.bindValue(QStringLiteral(":name"), QStringLiteral("woolly"));
        QVERIFY(q.exec());

        QVERIFY(q.prepare(QStringLiteral("SELECT name FROM sample WHERE id = :id")));
        q.bindValue(QStringLiteral(":id"), 1);
        QVERIFY(q.exec());
        QVERIFY(q.next());
        QCOMPARE(q.value(0).toString(), QStringLiteral("woolly"));
    }
}

// Phase 2 replaced Phase 1's two-table schema (spec phase-2-memory R1.1, R5.5).
void DatabaseTest::createsTheSchemaTables()
{
    Database db(QStringLiteral("t_tables"));
    QVERIFY2(db.open(m_dir.filePath(QStringLiteral("tables.sqlite"))), qPrintable(db.lastError()));

    QStringList tables;
    {
        QSqlQuery q(db.handle());
        QVERIFY(q.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type = 'table' "
                                      "AND name NOT LIKE 'sqlite_%' ORDER BY name")));
        while (q.next()) {
            tables << q.value(0).toString();
        }
    }
    QCOMPARE(tables, (QStringList{QStringLiteral("action_history"), QStringLiteral("behaviour_events"),
                                  QStringLiteral("file_patterns"), QStringLiteral("gap_log"),
                                  QStringLiteral("permissions"),
                                  QStringLiteral("preferences"), QStringLiteral("schema_version"),
                                  QStringLiteral("settings")}));
}

void DatabaseTest::recordsSchemaVersionOnce()
{
    const QString path = m_dir.filePath(QStringLiteral("version.sqlite"));
    {
        Database first(QStringLiteral("t_version_a"));
        QVERIFY(first.open(path));
    }
    Database second(QStringLiteral("t_version_b"));
    QVERIFY(second.open(path)); // reopening must not add a second row

    QSqlQuery q(second.handle());
    QVERIFY(q.exec(QStringLiteral("SELECT version FROM schema_version")));
    QVERIFY(q.next());
    QCOMPARE(q.value(0).toInt(), Database::schemaVersion);
    QVERIFY(!q.next());
}

void DatabaseTest::settingsRoundTrip()
{
    const QString path = m_dir.filePath(QStringLiteral("settings.sqlite"));
    {
        Database db(QStringLiteral("t_settings_a"));
        QVERIFY(db.open(path));
        QVERIFY(db.setSetting(QStringLiteral("name"), QStringLiteral("Shepard")));
        QVERIFY(db.setSetting(QStringLiteral("name"), QStringLiteral("Dolly"))); // replaces
    }
    Database reopened(QStringLiteral("t_settings_b"));
    QVERIFY(reopened.open(path));
    bool ok = false;
    QCOMPARE(reopened.setting(QStringLiteral("name"), &ok), QStringLiteral("Dolly"));
    QVERIFY(ok);
}

void DatabaseTest::missingSettingIsReported()
{
    Database db(QStringLiteral("t_missing"));
    QVERIFY(db.open(m_dir.filePath(QStringLiteral("missing.sqlite"))));
    bool ok = true;
    QVERIFY(db.setting(QStringLiteral("no_such_key"), &ok).isEmpty());
    QVERIFY(!ok);
}

void DatabaseTest::unopenablePathFailsCleanly()
{
    Database db(QStringLiteral("t_bad"));
    const QString bad = m_dir.filePath(QStringLiteral("no/such/folder/db.sqlite"));
    QVERIFY(!db.open(bad));
    QVERIFY(!db.isOpen());
    QVERIFY(!db.lastError().isEmpty());
}

void DatabaseTest::settingsNeedAnOpenDatabase()
{
    Database db(QStringLiteral("t_closed"));
    bool ok = true;
    QVERIFY(db.setting(QStringLiteral("anything"), &ok).isEmpty());
    QVERIFY(!ok);
    QVERIFY(!db.setSetting(QStringLiteral("anything"), QStringLiteral("x")));
}

QTEST_GUILESS_MAIN(DatabaseTest)
#include "tst_database.moc"
