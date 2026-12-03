// The Phase 2 tables: create, read, update and delete for each, plus the
// undo rules for moves and how stored permissions relate to the policy.
#include "memory/Database.h"
#include "security/PermissionPolicy.h"

#include <QSqlQuery>
#include <QTimeZone>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>
#include <memory>

using namespace esheep;

class MemoryTablesTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void preferencesCrud();
    void preferencesRejectBadInput();
    void eventsCreateReadDelete();
    void eventsFilterAndOrder();
    void patternsCrud();
    void actionHistoryCrud();
    void undoReturnsTheReverseMove();
    void undoOnlyFromCompleted();
    void undoOnlyOnce();
    void movesNeedBothPaths();
    void permissionsCrud();
    void permissionsDoNotOverrideThePolicy();
    void actionNamesRoundTrip();
    void everythingFailsCleanlyWhenClosed();
    void valuesAreBoundNotSpliced();

private:
    QTemporaryDir m_dir;
    std::unique_ptr<Database> m_db;
    int m_count = 0;
    QDateTime at(int seconds) const { return QDateTime::fromSecsSinceEpoch(1'800'000'000 + seconds, QTimeZone::UTC); }
};

void MemoryTablesTest::init()
{
    QVERIFY(m_dir.isValid());
    m_db = std::make_unique<Database>(QStringLiteral("tables_%1").arg(++m_count));
    QVERIFY2(m_db->open(m_dir.filePath(QStringLiteral("t%1.sqlite").arg(m_count))), qPrintable(m_db->lastError()));
}

void MemoryTablesTest::cleanup()
{
    m_db.reset();
}

// ---- preferences ----

void MemoryTablesTest::preferencesCrud()
{
    Database &db = *m_db;
    const qint64 id = db.setPreference(QStringLiteral("destination"), QStringLiteral("pdf"),
                                       QStringLiteral("Documents"), 0.4, at(1));
    QVERIFY(id > 0);

    auto p = db.preference(QStringLiteral("destination"), QStringLiteral("pdf"));
    QVERIFY(p);
    QCOMPARE(p->id, id);
    QCOMPARE(p->value, QStringLiteral("Documents"));
    QCOMPARE(p->confidence, 0.4);
    QCOMPARE(p->updatedAt, at(1));

    // update keeps the same row
    QCOMPARE(db.setPreference(QStringLiteral("destination"), QStringLiteral("pdf"),
                              QStringLiteral("Documents/Invoices"), 0.9, at(2)), id);
    p = db.preference(QStringLiteral("destination"), QStringLiteral("pdf"));
    QCOMPARE(p->value, QStringLiteral("Documents/Invoices"));
    QCOMPARE(p->confidence, 0.9);
    QCOMPARE(p->updatedAt, at(2));

    QVERIFY(db.setPreference(QStringLiteral("destination"), QStringLiteral("png"), QStringLiteral("Pictures"), 0.5) > 0);
    QVERIFY(db.setPreference(QStringLiteral("quiet"), QStringLiteral("hours"), QStringLiteral("22-07"), 1.0) > 0);
    QCOMPARE(db.preferences().size(), 3);
    QCOMPARE(db.preferences(QStringLiteral("destination")).size(), 2);
    QCOMPARE(db.preferences(QStringLiteral("destination")).first().key, QStringLiteral("pdf"));

    QVERIFY(db.removePreference(QStringLiteral("destination"), QStringLiteral("pdf")));
    QVERIFY(!db.preference(QStringLiteral("destination"), QStringLiteral("pdf")));
    QVERIFY(!db.removePreference(QStringLiteral("destination"), QStringLiteral("pdf"))); // already gone

    QVERIFY(db.clearPreferences());
    QVERIFY(db.preferences().isEmpty());
}

void MemoryTablesTest::preferencesRejectBadInput()
{
    Database &db = *m_db;
    QCOMPARE(db.setPreference(QString(), QStringLiteral("k"), QStringLiteral("v"), 0.5), qint64(-1));
    QCOMPARE(db.setPreference(QStringLiteral("c"), QString(), QStringLiteral("v"), 0.5), qint64(-1));
    QCOMPARE(db.setPreference(QStringLiteral("c"), QStringLiteral("k"), QStringLiteral("v"), 1.5), qint64(-1));
    QCOMPARE(db.setPreference(QStringLiteral("c"), QStringLiteral("k"), QStringLiteral("v"), -0.1), qint64(-1));
    QCOMPARE(db.setPreference(QStringLiteral("c"), QStringLiteral("k"), QStringLiteral("v"), std::nan("")), qint64(-1));
    QVERIFY(!db.lastError().isEmpty());
    QVERIFY(db.preferences().isEmpty());
}

// ---- behaviour events ----

void MemoryTablesTest::eventsCreateReadDelete()
{
    Database &db = *m_db;
    BehaviourEvent e;
    e.occurredAt = at(10);
    e.kind = QStringLiteral("move");
    e.fileType = QStringLiteral("pdf");
    e.sourceFolder = QStringLiteral("C:/Users/you/Downloads");
    e.destinationFolder = QStringLiteral("C:/Users/you/Documents");
    e.detail = QStringLiteral("moved by hand");
    const qint64 id = db.addEvent(e);
    QVERIFY(id > 0);

    const auto read = db.event(id);
    QVERIFY(read);
    QCOMPARE(read->occurredAt, at(10));
    QCOMPARE(read->kind, e.kind);
    QCOMPARE(read->fileType, e.fileType);
    QCOMPARE(read->sourceFolder, e.sourceFolder);
    QCOMPARE(read->destinationFolder, e.destinationFolder);
    QCOMPARE(read->detail, e.detail);

    QVERIFY(db.removeEvent(id));
    QVERIFY(!db.event(id));
    QVERIFY(!db.removeEvent(id));

    BehaviourEvent noKind;
    QCOMPARE(db.addEvent(noKind), qint64(-1));
}

void MemoryTablesTest::eventsFilterAndOrder()
{
    Database &db = *m_db;
    for (int i = 0; i < 5; ++i) {
        BehaviourEvent e;
        e.occurredAt = at(i * 100);
        e.kind = QStringLiteral("move");
        e.detail = QString::number(i);
        QVERIFY(db.addEvent(e) > 0);
    }
    const QList<BehaviourEvent> all = db.events();
    QCOMPARE(all.size(), 5);
    QCOMPARE(all.first().detail, QStringLiteral("4")); // newest first
    QCOMPARE(db.events(2).size(), 2);
    QCOMPARE(db.events(0, at(250)).size(), 2);          // 300 and 400
    QVERIFY(db.clearEvents());
    QVERIFY(db.events().isEmpty());
}

// ---- file patterns ----

void MemoryTablesTest::patternsCrud()
{
    Database &db = *m_db;
    const QString dl = QStringLiteral("Downloads"), docs = QStringLiteral("Documents");
    const qint64 id = db.recordPattern(QStringLiteral("pdf"), dl, docs, at(1));
    QVERIFY(id > 0);
    QCOMPARE(db.recordPattern(QStringLiteral("pdf"), dl, docs, at(2)), id); // same pattern
    QCOMPARE(db.recordPattern(QStringLiteral("pdf"), dl, docs, at(3)), id);

    auto p = db.pattern(id);
    QVERIFY(p);
    QCOMPARE(p->occurrences, 3);
    QCOMPARE(p->lastSeen, at(3));
    QCOMPARE(p->confidence, 0.0);
    QVERIFY(!p->confirmed);

    QVERIFY(db.updatePattern(id, 0.8, true));
    p = db.pattern(id);
    QCOMPARE(p->confidence, 0.8);
    QVERIFY(p->confirmed);
    QVERIFY(!db.updatePattern(id, 1.2, true));      // bad confidence
    QVERIFY(!db.updatePattern(99999, 0.5, false));  // no such pattern

    const qint64 other = db.recordPattern(QStringLiteral("png"), dl, QStringLiteral("Pictures"));
    QVERIFY(other > 0 && other != id);
    QCOMPARE(db.patterns().size(), 2);
    QCOMPARE(db.patterns().first().id, id); // most occurrences first

    QCOMPARE(db.recordPattern(QString(), dl, docs), qint64(-1));
    QVERIFY(db.removePattern(other));
    QVERIFY(!db.pattern(other));
    QVERIFY(db.clearPatterns());
    QVERIFY(db.patterns().isEmpty());
}

// ---- action history ----

void MemoryTablesTest::actionHistoryCrud()
{
    Database &db = *m_db;
    const qint64 id = db.recordMove(QStringLiteral("Move report.pdf to Documents"),
                                    QStringLiteral("C:/Downloads/report.pdf"),
                                    QStringLiteral("C:/Documents/report.pdf"),
                                    ActionStatus::Proposed, at(5));
    QVERIFY(id > 0);

    auto a = db.action(id);
    QVERIFY(a);
    QCOMPARE(a->kind, QStringLiteral("move"));
    QCOMPARE(a->status, ActionStatus::Proposed);
    QCOMPARE(a->createdAt, at(5));
    QVERIFY(!a->completedAt.isValid());

    QVERIFY(db.setActionStatus(id, ActionStatus::Completed, at(6)));
    a = db.action(id);
    QCOMPARE(a->status, ActionStatus::Completed);
    QCOMPARE(a->completedAt, at(6));
    QVERIFY(!db.setActionStatus(id, ActionStatus::Rejected)); // no longer proposed

    const qint64 rejected = db.recordMove(QStringLiteral("x"), QStringLiteral("a"), QStringLiteral("b"),
                                          ActionStatus::Proposed, at(7));
    QVERIFY(db.setActionStatus(rejected, ActionStatus::Rejected));
    QVERIFY(!db.setActionStatus(rejected, ActionStatus::Undone)); // undo goes through markUndone
    QVERIFY(!db.setActionStatus(rejected, ActionStatus::Proposed));

    const QList<ActionRecord> list = db.actions();
    QCOMPARE(list.size(), 2);
    QCOMPARE(list.first().id, rejected); // newest first
    QCOMPARE(db.actions(1).size(), 1);

    QVERIFY(db.removeAction(rejected));
    QVERIFY(!db.action(rejected));
    QVERIFY(!db.removeAction(rejected));
}

void MemoryTablesTest::undoReturnsTheReverseMove()
{
    Database &db = *m_db;
    const qint64 id = db.recordMove(QStringLiteral("Tidied"), QStringLiteral("C:/Downloads/a.pdf"),
                                    QStringLiteral("C:/Documents/a.pdf"));
    const auto undo = db.undoMove(id);
    QVERIFY(undo);
    QCOMPARE(undo->actionId, id);
    QCOMPARE(undo->from, QStringLiteral("C:/Documents/a.pdf"));
    QCOMPARE(undo->to, QStringLiteral("C:/Downloads/a.pdf"));
}

void MemoryTablesTest::undoOnlyFromCompleted()
{
    Database &db = *m_db;
    const qint64 proposed = db.recordMove(QStringLiteral("p"), QStringLiteral("a"), QStringLiteral("b"),
                                          ActionStatus::Proposed);
    QVERIFY(!db.undoMove(proposed));
    QVERIFY(!db.markUndone(proposed));
    QCOMPARE(db.action(proposed)->status, ActionStatus::Proposed);

    const qint64 failed = db.recordMove(QStringLiteral("f"), QStringLiteral("a"), QStringLiteral("b"),
                                        ActionStatus::Failed);
    QVERIFY(!db.undoMove(failed));
    QVERIFY(!db.markUndone(failed));

    QVERIFY(!db.undoMove(424242));
    QVERIFY(!db.markUndone(424242));
}

void MemoryTablesTest::undoOnlyOnce()
{
    Database &db = *m_db;
    const qint64 id = db.recordMove(QStringLiteral("m"), QStringLiteral("a"), QStringLiteral("b"));
    QVERIFY(db.markUndone(id, at(9)));
    QVERIFY(!db.markUndone(id));   // second undo refused
    QVERIFY(!db.undoMove(id));     // and no undo data offered any more

    const auto a = db.action(id);
    QVERIFY(a);                    // the record is kept
    QCOMPARE(a->status, ActionStatus::Undone);
    QCOMPARE(a->undoneAt, at(9));
    QCOMPARE(a->sourcePath, QStringLiteral("a"));
}

void MemoryTablesTest::movesNeedBothPaths()
{
    Database &db = *m_db;
    QCOMPARE(db.recordMove(QStringLiteral("s"), QString(), QStringLiteral("b")), qint64(-1));
    QCOMPARE(db.recordMove(QStringLiteral("s"), QStringLiteral("a"), QString()), qint64(-1));
    QCOMPARE(db.recordMove(QStringLiteral("s"), QStringLiteral("a"), QStringLiteral("b"), ActionStatus::Undone),
             qint64(-1));
    QVERIFY(db.actions().isEmpty());
}

// ---- permissions ----

void MemoryTablesTest::permissionsCrud()
{
    Database &db = *m_db;
    const QString scope = QStringLiteral("pattern:7");
    QVERIFY(!db.isAuthorised(Action::MoveFile, scope));

    const qint64 id = db.grantPermission(Action::MoveFile, scope, at(1));
    QVERIFY(id > 0);
    QVERIFY(db.isAuthorised(Action::MoveFile, scope));
    QVERIFY(!db.isAuthorised(Action::MoveFile, QStringLiteral("pattern:8"))); // other scope
    QVERIFY(!db.isAuthorised(Action::DeleteFile, scope));                     // other action

    QList<PermissionGrant> list = db.permissions();
    QCOMPARE(list.size(), 1);
    QCOMPARE(list.first().action, Action::MoveFile);
    QCOMPARE(list.first().scope, scope);
    QCOMPARE(list.first().grantedAt, at(1));
    QVERIFY(list.first().isActive());

    QVERIFY(db.revokePermission(Action::MoveFile, scope, at(2)));
    QVERIFY(!db.isAuthorised(Action::MoveFile, scope));
    QVERIFY(!db.revokePermission(Action::MoveFile, scope)); // already revoked
    list = db.permissions();
    QCOMPARE(list.first().revokedAt, at(2));
    QVERIFY(!list.first().isActive());

    QCOMPARE(db.grantPermission(Action::MoveFile, scope, at(3)), id); // re-grant, same row
    QVERIFY(db.isAuthorised(Action::MoveFile, scope));
    QVERIFY(db.permissions().first().isActive());

    QCOMPARE(db.grantPermission(static_cast<Action>(99), scope), qint64(-1));
    QCOMPARE(db.grantPermission(Action::MoveFile, QString()), qint64(-1));
    QVERIFY(!db.isAuthorised(static_cast<Action>(99), scope));

    QVERIFY(db.removePermission(id));
    QVERIFY(db.permissions().isEmpty());
    QVERIFY(!db.removePermission(id));
}

void MemoryTablesTest::permissionsDoNotOverrideThePolicy()
{
    Database &db = *m_db;
    const QString scope = QStringLiteral("everything");
    for (int a = 0; a < 6; ++a) {
        QVERIFY(db.grantPermission(static_cast<Action>(a), scope) > 0);
    }
    for (PermissionLevel level : {PermissionLevel::Observe, PermissionLevel::Suggest,
                                  PermissionLevel::Approve, PermissionLevel::Automate}) {
        const auto decide = [&](Action action) {
            return PermissionPolicy::decide(level, action, db.isAuthorised(action, scope));
        };
        QVERIFY(decide(Action::DeleteFile) != Decision::Allow);
        QCOMPARE(decide(Action::RunProgram), Decision::Deny);
        QCOMPARE(decide(Action::ChangeSystemSetting), Decision::Deny);
    }
    // the one case a grant does change
    QCOMPARE(PermissionPolicy::decide(PermissionLevel::Automate, Action::MoveFile,
                                      db.isAuthorised(Action::MoveFile, scope)),
             Decision::Allow);
    QCOMPARE(PermissionPolicy::decide(PermissionLevel::Approve, Action::MoveFile,
                                      db.isAuthorised(Action::MoveFile, scope)),
             Decision::Ask);
}

void MemoryTablesTest::actionNamesRoundTrip()
{
    for (int a = 0; a < 6; ++a) {
        const auto action = static_cast<Action>(a);
        const QString name = PermissionPolicy::actionName(action);
        QVERIFY(!name.isEmpty());
        bool ok = false;
        QCOMPARE(PermissionPolicy::actionFromName(name, &ok), action);
        QVERIFY(ok);
    }
    QVERIFY(PermissionPolicy::actionName(static_cast<Action>(6)).isEmpty());
    QVERIFY(PermissionPolicy::actionName(static_cast<Action>(-1)).isEmpty());
    for (const QString &bad : {QString(), QStringLiteral("movefile"), QStringLiteral("Format"), QStringLiteral("MoveFile ")}) {
        bool ok = true;
        PermissionPolicy::actionFromName(bad, &ok);
        QVERIFY(!ok);
    }

    // a row with a name this build does not know is never listed as a grant
    QSqlQuery q(m_db->handle());
    QVERIFY(q.exec(QStringLiteral("INSERT INTO permissions (action, scope, granted_at) VALUES ('FormatDisk', 's', 0)")));
    QVERIFY(m_db->permissions().isEmpty());
}

void MemoryTablesTest::everythingFailsCleanlyWhenClosed()
{
    Database closed(QStringLiteral("tables_closed"));
    QCOMPARE(closed.setPreference(QStringLiteral("c"), QStringLiteral("k"), QStringLiteral("v"), 0.5), qint64(-1));
    QVERIFY(!closed.preference(QStringLiteral("c"), QStringLiteral("k")));
    QVERIFY(closed.preferences().isEmpty());
    BehaviourEvent e;
    e.kind = QStringLiteral("move");
    QCOMPARE(closed.addEvent(e), qint64(-1));
    QVERIFY(closed.events().isEmpty());
    QCOMPARE(closed.recordPattern(QStringLiteral("pdf"), QStringLiteral("a"), QStringLiteral("b")), qint64(-1));
    QVERIFY(closed.patterns().isEmpty());
    QCOMPARE(closed.recordMove(QStringLiteral("s"), QStringLiteral("a"), QStringLiteral("b")), qint64(-1));
    QVERIFY(!closed.undoMove(1));
    QVERIFY(!closed.markUndone(1));
    QCOMPARE(closed.grantPermission(Action::MoveFile, QStringLiteral("s")), qint64(-1));
    QVERIFY(!closed.isAuthorised(Action::MoveFile, QStringLiteral("s")));
    QVERIFY(!closed.clearPreferences());
    QVERIFY(!closed.lastError().isEmpty());
}

void MemoryTablesTest::valuesAreBoundNotSpliced()
{
    Database &db = *m_db;
    const QString nasty = QStringLiteral("x'); DROP TABLE preferences; --");
    QVERIFY(db.setPreference(nasty, nasty, nasty, 0.5) > 0);
    const auto p = db.preference(nasty, nasty);
    QVERIFY(p);
    QCOMPARE(p->value, nasty);
    QVERIFY(db.grantPermission(Action::MoveFile, nasty) > 0);
    QVERIFY(db.isAuthorised(Action::MoveFile, nasty));
    QCOMPARE(db.preferences().size(), 1); // the table is still there
}

QTEST_GUILESS_MAIN(MemoryTablesTest)
#include "tst_memory_tables.moc"
