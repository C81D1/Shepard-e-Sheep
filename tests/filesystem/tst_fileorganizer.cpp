// FileOrganizer: every SECURITY.md §4 check, conflicts, locks, review, undo.
// Every test also checks that no file was lost.
#include "filesystem/FileOrganizer.h"
#include "filesystem/FileScanner.h"
#include "fs_test_helpers.h"
#include "memory/Database.h"

#include <QTemporaryDir>
#include <QtTest>

using namespace esheep;

class FileOrganizerTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void movesAndRecords();
    void observeAndSuggestDenyMoves();
    void approveNeedsTheUsersClick();
    void automateUsesPriorAuthorisation();
    void refusesSourcesOutside();
    void refusesDestinationsOutside();
    void refusesLinks();
    void conflictsNeverOverwrite();
    void lockedFileFailsCleanly();
    void sameFolderIsRefused();
    void needsADatabase();
    void duplicatesGoToReview();
    void undoMovesBack();
    void undoNeverOverwrites();
    void undoOnlyOnce();
    void undoFollowsThePolicy();
    void undoWhenTheFileIsGone();

private:
    QString file(const QString &rel, const QByteArray &bytes = "content")
    {
        return fstest::write(m_root + QLatin1Char('/') + rel, bytes);
    }
    std::unique_ptr<QTemporaryDir> m_tmp;
    std::unique_ptr<Database> m_db;
    QString m_root, m_outside;
    int m_before = 0;
    int m_n = 0;
};

void FileOrganizerTest::init()
{
    if (m_tmp) {
        fstest::makeWritable(m_tmp->path());
    }
    m_tmp = std::make_unique<QTemporaryDir>();
    QVERIFY(m_tmp->isValid());
    const QString base = FileScanner::canonical(m_tmp->path());
    m_root = base + QStringLiteral("/watched");
    m_outside = base + QStringLiteral("/private");
    QDir().mkpath(m_root);
    QDir().mkpath(m_outside);
    fstest::write(m_outside + QStringLiteral("/keep-out.txt"), "private");
    m_db = std::make_unique<Database>(QStringLiteral("org_%1").arg(++m_n));
    QVERIFY(m_db->open(base + QStringLiteral("/history.sqlite")));
    m_before = -1;
}

void FileOrganizerTest::cleanup()
{
    if (m_before >= 0) {
        // Nothing deleted, anywhere in the test area.
        QCOMPARE(fstest::countFiles(m_root) + fstest::countFiles(m_outside), m_before);
    }
    m_db.reset();
}

void FileOrganizerTest::movesAndRecords()
{
    const QString src = file(QStringLiteral("Downloads/report.pdf"), "pdf bytes");
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    FileOrganizer org(m_db.get(), {m_root});
    const MoveOutcome o = org.move(src, m_root + QStringLiteral("/Documents"), QStringLiteral("Moved report.pdf"),
                                   PermissionLevel::Approve, true);
    QVERIFY2(o.ok, qPrintable(o.error));
    QCOMPARE(o.finalPath, m_root + QStringLiteral("/Documents/report.pdf"));
    QVERIFY(!QFileInfo::exists(src));
    QCOMPARE(fstest::read(o.finalPath), QByteArray("pdf bytes"));
    const auto rec = m_db->action(o.actionId);
    QVERIFY(rec);
    QCOMPARE(rec->status, ActionStatus::Completed);
    QCOMPARE(rec->sourcePath, src);
    QCOMPARE(rec->destinationPath, o.finalPath);
}

void FileOrganizerTest::observeAndSuggestDenyMoves()
{
    const QString src = file(QStringLiteral("a.txt"));
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    FileOrganizer org(m_db.get(), {m_root});
    for (PermissionLevel level : {PermissionLevel::Observe, PermissionLevel::Suggest}) {
        const MoveOutcome o = org.move(src, m_root + QStringLiteral("/Elsewhere"), QStringLiteral("x"), level, true, true);
        QVERIFY(!o.ok);
        QVERIFY(!o.error.isEmpty());
    }
    QVERIFY(QFileInfo::exists(src));
    QVERIFY(!QFileInfo::exists(m_root + QStringLiteral("/Elsewhere"))); // nothing created either
    QVERIFY(m_db->actions().isEmpty());                                  // and nothing recorded
}

void FileOrganizerTest::approveNeedsTheUsersClick()
{
    const QString src = file(QStringLiteral("a.txt"));
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    FileOrganizer org(m_db.get(), {m_root});
    QVERIFY(!org.move(src, m_root + QStringLiteral("/B"), QStringLiteral("x"), PermissionLevel::Approve, false).ok);
    QVERIFY(!org.move(src, m_root + QStringLiteral("/B"), QStringLiteral("x"), PermissionLevel::Approve, false, true).ok);
    QVERIFY(QFileInfo::exists(src));
    QVERIFY(org.move(src, m_root + QStringLiteral("/B"), QStringLiteral("x"), PermissionLevel::Approve, true).ok);
}

void FileOrganizerTest::automateUsesPriorAuthorisation()
{
    const QString a = file(QStringLiteral("a.txt"));
    const QString b = file(QStringLiteral("b.txt"));
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    FileOrganizer org(m_db.get(), {m_root});
    QVERIFY(!org.move(a, m_root + QStringLiteral("/B"), QStringLiteral("x"), PermissionLevel::Automate, false, false).ok);
    QVERIFY(org.move(a, m_root + QStringLiteral("/B"), QStringLiteral("x"), PermissionLevel::Automate, false, true).ok);
    QVERIFY(org.move(b, m_root + QStringLiteral("/B"), QStringLiteral("x"), PermissionLevel::Automate, true, false).ok);
}

void FileOrganizerTest::refusesSourcesOutside()
{
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    FileOrganizer org(m_db.get(), {m_root});
    const QString outside = m_outside + QStringLiteral("/keep-out.txt");
    QVERIFY(!org.move(outside, m_root + QStringLiteral("/B"), QStringLiteral("x"), PermissionLevel::Approve, true).ok);
    QVERIFY(QFileInfo::exists(outside));
    QVERIFY(!org.move(m_root + QStringLiteral("/missing.txt"), m_root + QStringLiteral("/B"), QStringLiteral("x"),
                      PermissionLevel::Approve, true).ok);
}

void FileOrganizerTest::refusesDestinationsOutside()
{
    const QString src = file(QStringLiteral("a.txt"));
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    FileOrganizer org(m_db.get(), {m_root});
    QVERIFY(!org.move(src, m_outside, QStringLiteral("x"), PermissionLevel::Approve, true).ok);
    QVERIFY(!org.move(src, m_root + QStringLiteral("/../private"), QStringLiteral("x"), PermissionLevel::Approve, true).ok);
    QVERIFY(!org.move(src, QString(), QStringLiteral("x"), PermissionLevel::Approve, true).ok);
    QVERIFY(QFileInfo::exists(src));
    QCOMPARE(fstest::countFiles(m_outside), 1);
}

void FileOrganizerTest::refusesLinks()
{
    const QString real = file(QStringLiteral("real.txt"));
    const QString shortcut = m_root + QStringLiteral("/real.txt.lnk");
    QVERIFY(QFile::link(real, shortcut));
    const QString junction = m_root + QStringLiteral("/into-private");
    QVERIFY(fstest::makeJunction(junction, m_outside));
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    FileOrganizer org(m_db.get(), {m_root});
    // A shortcut as the source.
    QVERIFY(!org.move(shortcut, m_root + QStringLiteral("/B"), QStringLiteral("x"), PermissionLevel::Approve, true).ok);
    // A junction as the destination: it points outside.
    QVERIFY(!org.move(real, junction, QStringLiteral("x"), PermissionLevel::Approve, true).ok);
    QVERIFY(!org.move(real, junction + QStringLiteral("/deeper"), QStringLiteral("x"), PermissionLevel::Approve, true).ok);
    QVERIFY(QFileInfo::exists(real));
    QCOMPARE(fstest::countFiles(m_outside), 1);
    // A file reached through the junction is outside too.
    QVERIFY(!org.move(junction + QStringLiteral("/keep-out.txt"), m_root + QStringLiteral("/B"), QStringLiteral("x"),
                      PermissionLevel::Approve, true).ok);
}

void FileOrganizerTest::conflictsNeverOverwrite()
{
    const QString src = file(QStringLiteral("in/report.pdf"), "new");
    const QString existing = file(QStringLiteral("out/report.pdf"), "existing");
    const QString existing2 = file(QStringLiteral("out/report (2).pdf"), "existing 2");
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    FileOrganizer org(m_db.get(), {m_root});
    const MoveOutcome o = org.move(src, m_root + QStringLiteral("/out"), QStringLiteral("x"), PermissionLevel::Approve, true);
    QVERIFY2(o.ok, qPrintable(o.error));
    QCOMPARE(o.finalPath, m_root + QStringLiteral("/out/report (3).pdf"));
    QCOMPARE(fstest::read(existing), QByteArray("existing"));
    QCOMPARE(fstest::read(existing2), QByteArray("existing 2"));
    QCOMPARE(fstest::read(o.finalPath), QByteArray("new"));
    QCOMPARE(FileOrganizer::freeName(m_root + QStringLiteral("/out"), QStringLiteral("fresh.txt")),
             m_root + QStringLiteral("/out/fresh.txt"));
    QCOMPARE(FileOrganizer::freeName(m_root + QStringLiteral("/out"), QStringLiteral("report.pdf")),
             m_root + QStringLiteral("/out/report (4).pdf"));
}

void FileOrganizerTest::lockedFileFailsCleanly()
{
    const QString src = file(QStringLiteral("busy.docx"), "being edited");
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    FileOrganizer org(m_db.get(), {m_root});
    MoveOutcome o;
    {
        fstest::Lock lock(src);
        QVERIFY2(lock.held(), "could not lock the test file");
        o = org.move(src, m_root + QStringLiteral("/Documents"), QStringLiteral("x"), PermissionLevel::Approve, true);
    }
    QVERIFY(!o.ok);
    QVERIFY(o.error.contains(QStringLiteral("in use")));
    QVERIFY(QFileInfo::exists(src));
    QCOMPARE(fstest::read(src), QByteArray("being edited"));
    QVERIFY(!QFileInfo::exists(m_root + QStringLiteral("/Documents/busy.docx")));
    const auto rec = m_db->action(o.actionId);
    QVERIFY(rec);
    QCOMPARE(rec->status, ActionStatus::Failed); // recorded, not hidden
    QVERIFY(!m_db->undoMove(o.actionId));        // and nothing to undo
}

void FileOrganizerTest::sameFolderIsRefused()
{
    const QString src = file(QStringLiteral("a.txt"));
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    FileOrganizer org(m_db.get(), {m_root});
    QVERIFY(!org.move(src, m_root, QStringLiteral("x"), PermissionLevel::Approve, true).ok);
    QVERIFY(m_db->actions().isEmpty());
}

void FileOrganizerTest::needsADatabase()
{
    const QString src = file(QStringLiteral("a.txt"));
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    FileOrganizer none(nullptr, {m_root});
    QVERIFY(!none.move(src, m_root + QStringLiteral("/B"), QStringLiteral("x"), PermissionLevel::Approve, true).ok);
    Database closed(QStringLiteral("org_closed"));
    FileOrganizer closedOrg(&closed, {m_root});
    QVERIFY(!closedOrg.move(src, m_root + QStringLiteral("/B"), QStringLiteral("x"), PermissionLevel::Approve, true).ok);
    QVERIFY(QFileInfo::exists(src));
}

void FileOrganizerTest::duplicatesGoToReview()
{
    const QString copy = file(QStringLiteral("Downloads/photo (1).jpg"), "same");
    const QString clash = file(QStringLiteral("eSheep Review/photo (1).jpg"), "already set aside earlier");
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    FileOrganizer org(m_db.get(), {m_root});
    QCOMPARE(org.reviewFolderFor(copy), m_root + QStringLiteral("/eSheep Review"));
    QVERIFY(org.reviewFolderFor(m_outside + QStringLiteral("/keep-out.txt")).isEmpty());
    const MoveOutcome o = org.moveToReview(copy, PermissionLevel::Approve, true);
    QVERIFY2(o.ok, qPrintable(o.error));
    QCOMPARE(o.finalPath, m_root + QStringLiteral("/eSheep Review/photo (1) (2).jpg"));
    QCOMPARE(fstest::read(clash), QByteArray("already set aside earlier"));
    QVERIFY(m_db->undoMove(o.actionId)); // can be undone like any move
    // The scanner does not list the review folder, so it is not re-offered.
    for (const auto &f : FileScanner::scan({m_root}).files) {
        QVERIFY(!f.path.contains(QStringLiteral("eSheep Review")));
    }
}

void FileOrganizerTest::undoMovesBack()
{
    const QString src = file(QStringLiteral("Downloads/a.pdf"), "bytes");
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    FileOrganizer org(m_db.get(), {m_root});
    const MoveOutcome moved = org.move(src, m_root + QStringLiteral("/Documents"), QStringLiteral("x"),
                                       PermissionLevel::Approve, true);
    QVERIFY(moved.ok);
    // The original folder was emptied and removed by the user meanwhile.
    QVERIFY(QDir(m_root + QStringLiteral("/Downloads")).removeRecursively());
    const MoveOutcome back = org.undo(moved.actionId, PermissionLevel::Approve, true);
    QVERIFY2(back.ok, qPrintable(back.error));
    QCOMPARE(back.finalPath, src);
    QCOMPARE(fstest::read(src), QByteArray("bytes"));
    QVERIFY(!QFileInfo::exists(moved.finalPath));
    QCOMPARE(m_db->action(moved.actionId)->status, ActionStatus::Undone);
}

void FileOrganizerTest::undoNeverOverwrites()
{
    const QString src = file(QStringLiteral("a.txt"), "original");
    FileOrganizer org(m_db.get(), {m_root});
    const MoveOutcome moved = org.move(src, m_root + QStringLiteral("/B"), QStringLiteral("x"), PermissionLevel::Approve, true);
    QVERIFY(moved.ok);
    file(QStringLiteral("a.txt"), "a new file with the same name");
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    const MoveOutcome back = org.undo(moved.actionId, PermissionLevel::Approve, true);
    QVERIFY(!back.ok);
    QCOMPARE(fstest::read(src), QByteArray("a new file with the same name"));
    QCOMPARE(fstest::read(moved.finalPath), QByteArray("original"));
    QCOMPARE(m_db->action(moved.actionId)->status, ActionStatus::Completed); // still undoable later
}

void FileOrganizerTest::undoOnlyOnce()
{
    const QString src = file(QStringLiteral("a.txt"));
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    FileOrganizer org(m_db.get(), {m_root});
    const MoveOutcome moved = org.move(src, m_root + QStringLiteral("/B"), QStringLiteral("x"), PermissionLevel::Approve, true);
    QVERIFY(org.undo(moved.actionId, PermissionLevel::Approve, true).ok);
    QVERIFY(!org.undo(moved.actionId, PermissionLevel::Approve, true).ok);
    QVERIFY(!org.undo(424242, PermissionLevel::Approve, true).ok);
    QVERIFY(QFileInfo::exists(src));
}

void FileOrganizerTest::undoFollowsThePolicy()
{
    const QString src = file(QStringLiteral("a.txt"));
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    FileOrganizer org(m_db.get(), {m_root});
    const MoveOutcome moved = org.move(src, m_root + QStringLiteral("/B"), QStringLiteral("x"), PermissionLevel::Approve, true);
    QVERIFY(!org.undo(moved.actionId, PermissionLevel::Observe, true).ok);
    QVERIFY(!org.undo(moved.actionId, PermissionLevel::Suggest, true).ok);
    QVERIFY(!org.undo(moved.actionId, PermissionLevel::Approve, false).ok);
    QVERIFY(QFileInfo::exists(moved.finalPath));
    QVERIFY(org.undo(moved.actionId, PermissionLevel::Approve, true).ok);
}

void FileOrganizerTest::undoWhenTheFileIsGone()
{
    const QString src = file(QStringLiteral("a.txt"));
    FileOrganizer org(m_db.get(), {m_root});
    const MoveOutcome moved = org.move(src, m_root + QStringLiteral("/B"), QStringLiteral("x"), PermissionLevel::Approve, true);
    // The user moved it somewhere else by hand.
    QVERIFY(QFile::rename(moved.finalPath, m_root + QStringLiteral("/by-hand.txt")));
    m_before = fstest::countFiles(m_root) + fstest::countFiles(m_outside);
    const MoveOutcome back = org.undo(moved.actionId, PermissionLevel::Approve, true);
    QVERIFY(!back.ok);
    QVERIFY(!back.error.isEmpty());
    QVERIFY(!QFileInfo::exists(src));
}

QTEST_GUILESS_MAIN(FileOrganizerTest)
#include "tst_fileorganizer.moc"
