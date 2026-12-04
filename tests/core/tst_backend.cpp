// The real Backend against a temporary database: models come from the tables,
// actions change the tables, and settings survive a restart.
#include "Backend.h"
#include "filesystem/FileScanner.h"
#include "intelligence/PreferenceEngine.h"
#include "memory/Database.h"
#include "../filesystem/fs_test_helpers.h"

#ifdef MoveFile
#undef MoveFile // windows.h macro; clashes with esheep::Action::MoveFile
#endif

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using esheep::ActionStatus;
using esheep::Database;

class BackendTest : public QObject
{
    Q_OBJECT

private slots:
    void emptyDatabaseGivesEmptyModels();
    void modelsComeFromTheTables();
    void actionsChangeTheTables();
    void settingsSurviveARestart();
    void invalidSettingsAreRefused();
    void worksWithoutADatabase();
    void tidyAndUndoThroughTheWorker();
    void duplicatesRespectThePrivacySetting();
    void refusesBadWatchedFolders();
    void notThereIsACorrection();
    void actsOnlyWhenAllowed();
    void importNeedsApproval();
    void searchAndHandoff();
    void petSayFollowsSpeechBubbles();
    void learnsFromTheUsersOwnMove();
    void learningRespectsLimits();
    void monitorsFillTheSystemAndSecurityPages();
    void editingAPatternRule();
    void learningGraphFollowsTheDatabase();
    void helpOptionsRankWhatTheScanFound();
    void kiroIsBlockedWhileKeepLocalIsOn();
    void kiroNotInstalledShowsHowToInstall();
    void kiroRulesStillNeedApproval();
    void kiroFailuresChangeNothing();
    void cleanup();

private:
    QTemporaryDir m_dir;
    int m_n = 0;
    QString path() { return m_dir.filePath(QStringLiteral("b%1.sqlite").arg(++m_n)); }
    QString folder(const QString &name)
    {
        const QString p = m_dir.filePath(name);
        QDir().mkpath(p);
        return esheep::FileScanner::canonical(p);
    }
    // Waits until the file worker has finished whatever it is doing.
    static bool waitIdle(Backend &b)
    {
        QSignalSpy spy(&b, &Backend::filesChanged);
        for (int i = 0; i < 100 && b.scanning(); ++i) {
            spy.wait(100);
        }
        QTest::qWait(50);
        for (int i = 0; i < 100 && b.scanning(); ++i) {
            spy.wait(100);
        }
        return !b.scanning();
    }
};

void BackendTest::emptyDatabaseGivesEmptyModels()
{
    Database db(QStringLiteral("be_empty"));
    QVERIFY(db.open(path()));
    Backend b(&db);
    QVERIFY(b.learnedPatterns().isEmpty());
    QVERIFY(b.activityLog().isEmpty());
    QVERIFY(b.recentActions().isEmpty());
    QVERIFY(b.ledgerHistory().isEmpty());
    QVERIFY(b.watchedFolders().isEmpty());
    QCOMPARE(b.learningConfidence(), 0.0);
    QCOMPARE(b.healthScore(), -1);
    for (const char *name : {"toTidy", "duplicates", "flaggedItems", "statusRows", "storageBreakdown",
                             "healthNotes", "suggestions", "noticed", "activitySummary"}) {
        QVERIFY2(b.property(name).toList().isEmpty(), name); // no invented data
    }
    QVERIFY(b.property("storage").toMap().isEmpty());
}

void BackendTest::modelsComeFromTheTables()
{
    Database db(QStringLiteral("be_models"));
    QVERIFY(db.open(path()));
    const qint64 pid = db.recordPattern(QStringLiteral("pdf"), QStringLiteral("Downloads"), QStringLiteral("Documents"));
    QVERIFY(db.updatePattern(pid, 0.6, false));
    QVERIFY(db.recordMove(QStringLiteral("Moved report.pdf to Documents"), QStringLiteral("a"), QStringLiteral("b")) > 0);
    Backend b(&db);
    QCOMPARE(b.learnedPatterns().size(), 1);
    QCOMPARE(b.learnedPatterns().first().toMap().value("id").toLongLong(), pid);
    QCOMPARE(b.learningConfidence(), 0.6);
    QCOMPARE(b.patternsThisWeek(), 1);
    QCOMPARE(b.activityLog().size(), 1);
    QCOMPARE(b.activityLog().first().toMap().value("text").toString(), QStringLiteral("Moved report.pdf to Documents"));
    QCOMPARE(b.recentActions().size(), 1);
    QCOMPARE(b.ledgerHistory().size(), 1);
    QCOMPARE(b.ledgerHistory().first().toMap().value("day").toString(), QStringLiteral("Today"));
}

void BackendTest::actionsChangeTheTables()
{
    Database db(QStringLiteral("be_actions"));
    QVERIFY(db.open(path()));
    const qint64 a = db.recordPattern(QStringLiteral("pdf"), QStringLiteral("x"), QStringLiteral("y"));
    const qint64 c = db.recordPattern(QStringLiteral("png"), QStringLiteral("x"), QStringLiteral("z"));
    QVERIFY(db.setPreference(QStringLiteral("destination"), QStringLiteral("pdf"), QStringLiteral("y"), 0.5) > 0);
    esheep::BehaviourEvent e;
    e.kind = QStringLiteral("move");
    QVERIFY(db.addEvent(e) > 0);
    Backend b(&db);
    QSignalSpy changed(&b, &Backend::memoryChanged);

    QVERIFY(b.confirmPattern(a));
    QVERIFY(db.pattern(a)->confirmed);
    QVERIFY(b.confirmPattern(a)); // toggles back
    QVERIFY(!db.pattern(a)->confirmed);
    QVERIFY(!b.confirmPattern(999));

    QVERIFY(b.forgetPattern(c));
    QVERIFY(!db.pattern(c));
    QCOMPARE(b.learnedPatterns().size(), 1);
    QVERIFY(!b.forgetPattern(c));

    QVERIFY(b.forgetEverything());
    QVERIFY(db.patterns().isEmpty());
    QVERIFY(db.preferences().isEmpty());
    QVERIFY(db.events().isEmpty());
    QVERIFY(b.learnedPatterns().isEmpty());
    QVERIFY(changed.count() >= 4);
}

void BackendTest::settingsSurviveARestart()
{
    const QString file = path();
    {
        Database db(QStringLiteral("be_settings_a"));
        QVERIFY(db.open(file));
        Backend b(&db);
        QSignalSpy changed(&b, &Backend::settingsChanged);
        QVERIFY(b.setSetting(QStringLiteral("wander"), false));
        QVERIFY(b.setSetting(QStringLiteral("chatter"), 2));
        QVERIFY(b.setSetting(QStringLiteral("sheep_name"), QStringLiteral("Dolly")));
        QVERIFY(b.addWatchedFolder(folder(QStringLiteral("Downloads"))));
        QVERIFY(b.addWatchedFolder(folder(QStringLiteral("Photos"))));
        QVERIFY(b.removeWatchedFolder(folder(QStringLiteral("Photos"))));
        QVERIFY(!b.removeWatchedFolder(folder(QStringLiteral("Photos"))));
        QVERIFY(b.setCharm(QStringLiteral("approve")));
        QCOMPARE(changed.count(), 6);
    }
    Database db(QStringLiteral("be_settings_b"));
    QVERIFY(db.open(file));
    Backend restarted(&db);
    QCOMPARE(restarted.settings().value("wander").toBool(), false);
    QCOMPARE(restarted.settings().value("chatter").toInt(), 2);
    QCOMPARE(restarted.settings().value("sheep_name").toString(), QStringLiteral("Dolly"));
    QCOMPARE(restarted.watchedFolders().size(), 1);
    QCOMPARE(restarted.watchedFolders().first().toMap().value("path").toString(), folder(QStringLiteral("Downloads")));
    QCOMPARE(restarted.charm(), QStringLiteral("approve"));
    QCOMPARE(restarted.settings().value("sounds").toBool(), false); // untouched: default
}

void BackendTest::invalidSettingsAreRefused()
{
    Database db(QStringLiteral("be_invalid"));
    QVERIFY(db.open(path()));
    Backend b(&db);
    QSignalSpy changed(&b, &Backend::settingsChanged);
    QVERIFY(!b.setSetting(QStringLiteral("chatter"), 5));
    QVERIFY(!b.setSetting(QStringLiteral("wander"), QStringLiteral("no")));
    QVERIFY(!b.setSetting(QStringLiteral("permission_level"), QStringLiteral("automate")));
    QVERIFY(!b.setSetting(QStringLiteral("sheep_name"), QStringLiteral("   ")));
    QCOMPARE(changed.count(), 0);
    QCOMPARE(b.settings().value("chatter").toInt(), 1);
    QCOMPARE(b.charm(), QStringLiteral("observe")); // the level is only changed through setCharm
}

void BackendTest::worksWithoutADatabase()
{
    Backend b(nullptr);
    QVERIFY(b.learnedPatterns().isEmpty());
    QVERIFY(b.setSetting(QStringLiteral("wander"), false)); // kept for the session
    QCOMPARE(b.settings().value("wander").toBool(), false);
    QVERIFY(!b.confirmPattern(1));
    QVERIFY(!b.forgetEverything());
}

void BackendTest::tidyAndUndoThroughTheWorker()
{
    const QString root = folder(QStringLiteral("tidy"));
    const QString src = fstest::write(root + QStringLiteral("/Downloads/report.pdf"), "pdf");
    QDir().mkpath(root + QStringLiteral("/Documents"));
    Database db(QStringLiteral("be_tidy"));
    QVERIFY(db.open(path()));
    const qint64 pid = db.recordPattern(QStringLiteral("pdf"), root + QStringLiteral("/Downloads"),
                                        root + QStringLiteral("/Documents"));
    QVERIFY(pid > 0);
    // Two accepts: score 3/4 = 0.75, so the DecisionEngine says "ask".
    QVERIFY(esheep::PreferenceEngine::recordOutcome(&db, pid, true));
    QVERIFY(esheep::PreferenceEngine::recordOutcome(&db, pid, true));
    Backend b(&db);
    QVERIFY(b.setCharm(QStringLiteral("approve")));
    QVERIFY(waitIdle(b));
    QVERIFY(b.addWatchedFolder(root)); // starts a scan on the worker thread
    QVERIFY(waitIdle(b));
    QCOMPARE(b.toTidy().size(), 1);
    const QVariantMap group = b.toTidy().first().toMap();
    QCOMPARE(group.value("from").toString(), QStringLiteral("Downloads"));
    QCOMPARE(group.value("to").toString(), QStringLiteral("Documents"));
    QCOMPARE(group.value("desc").toString(), QStringLiteral("1 pdf file"));

    QSignalSpy done(&b, &Backend::taskFinished);
    QVERIFY(b.tidyGroup(0));
    QVERIFY(waitIdle(b));
    QVERIFY2(b.filesMessage().isEmpty(), qPrintable(b.filesMessage()));
    QVERIFY(!QFileInfo::exists(src));
    QVERIFY(QFileInfo::exists(root + QStringLiteral("/Documents/report.pdf")));
    QCOMPARE(done.count(), 1); // the sheep is told so it can celebrate
    QCOMPARE(b.activityLog().size(), 1);
    const QVariantMap entry = b.activityLog().first().toMap();
    QCOMPARE(entry.value("canUndo").toBool(), true);
    QVERIFY(b.toTidy().isEmpty()); // rescanned: nothing left to tidy
    QCOMPARE(db.pattern(pid)->accepts, 3); // the Tidy click was one accepted verdict
    QCOMPARE(db.pattern(pid)->total, 3);
    QCOMPARE(db.action(entry.value("id").toLongLong())->patternId, pid);

    QVERIFY(b.undoAction(entry.value("id").toLongLong()));
    QVERIFY(waitIdle(b));
    QVERIFY(QFileInfo::exists(src));
    QVERIFY(!QFileInfo::exists(root + QStringLiteral("/Documents/report.pdf")));
    QCOMPARE(b.activityLog().first().toMap().value("undone").toBool(), true);
    QCOMPARE(b.activityLog().first().toMap().value("canUndo").toBool(), false);
    // Undoing a pattern's move is a correction.
    QCOMPARE(db.pattern(pid)->accepts, 3);
    QCOMPARE(db.pattern(pid)->total, 4);
    QCOMPARE(db.events(1).first().kind, QStringLiteral("correction"));
}

void BackendTest::notThereIsACorrection()
{
    const QString root = folder(QStringLiteral("notthere"));
    const QString src = fstest::write(root + QStringLiteral("/Downloads/a.pdf"), "pdf");
    Database db(QStringLiteral("be_notthere"));
    QVERIFY(db.open(path()));
    const qint64 pid = db.recordPattern(QStringLiteral("pdf"), root + QStringLiteral("/Downloads"),
                                        root + QStringLiteral("/Documents"));
    QVERIFY(esheep::PreferenceEngine::recordOutcome(&db, pid, true)); // 2/3: ask
    Backend b(&db);
    QSignalSpy said(&b, &Backend::petSay);
    QVERIFY(b.setCharm(QStringLiteral("approve")));
    QVERIFY(waitIdle(b));
    QVERIFY(b.addWatchedFolder(root));
    QVERIFY(waitIdle(b));
    QCOMPARE(b.toTidy().size(), 1);
    QVERIFY(said.count() >= 1); // "ready to tidy" reaches the pet

    QVERIFY(b.notThere(0));
    QVERIFY(b.toTidy().isEmpty());
    QCOMPARE(db.pattern(pid)->accepts, 1);
    QCOMPARE(db.pattern(pid)->total, 2); // score 2/4 = 0.5: back to observing
    QVERIFY(QFileInfo::exists(src));     // nothing moved
    b.rescan();
    QVERIFY(waitIdle(b));
    QVERIFY(b.toTidy().isEmpty());
    QVERIFY(!b.notThere(0));
    QCOMPARE(b.learnedPatterns().first().toMap().value("verdict").toString(), QStringLiteral("observe"));
}

void BackendTest::actsOnlyWhenAllowed()
{
    const QString root = folder(QStringLiteral("act"));
    const QString src = fstest::write(root + QStringLiteral("/Downloads/a.pdf"), "pdf");
    const QString dest = root + QStringLiteral("/Documents/a.pdf");
    Database db(QStringLiteral("be_act"));
    QVERIFY(db.open(path()));
    const qint64 pid = db.recordPattern(QStringLiteral("pdf"), root + QStringLiteral("/Downloads"),
                                        root + QStringLiteral("/Documents"));
    for (int i = 0; i < 10; ++i) {
        QVERIFY(esheep::PreferenceEngine::recordOutcome(&db, pid, true)); // 10 of 10: 11/12 = 0.92
    }
    Backend b(&db);
    QVERIFY(b.setCharm(QStringLiteral("automate")));
    QVERIFY(waitIdle(b));
    QVERIFY(b.addWatchedFolder(root));
    QVERIFY(waitIdle(b));
    // Eligible but not granted: it asks.
    QVERIFY(QFileInfo::exists(src));
    QCOMPARE(b.toTidy().size(), 1);
    QCOMPARE(b.learnedPatterns().first().toMap().value("canAutomate").toBool(), true);
    QCOMPARE(b.learnedPatterns().first().toMap().value("verdict").toString(), QStringLiteral("ask"));

    // Granted, but the collar is at Approve: still asks.
    QVERIFY(b.setCharm(QStringLiteral("approve")));
    QVERIFY(b.allowAutomation(pid));
    QVERIFY(waitIdle(b));
    QVERIFY(QFileInfo::exists(src));
    QCOMPARE(b.toTidy().size(), 1);

    // Granted and Automate: it moves the file by itself, recorded and undoable.
    QSignalSpy done(&b, &Backend::taskFinished);
    QVERIFY(b.setCharm(QStringLiteral("automate")));
    QVERIFY(waitIdle(b));
    QVERIFY(!QFileInfo::exists(src));
    QVERIFY(QFileInfo::exists(dest));
    QVERIFY(b.toTidy().isEmpty());
    QCOMPARE(done.count(), 1);
    const QVariantMap entry = b.activityLog().first().toMap();
    QCOMPARE(entry.value("canUndo").toBool(), true);
    QCOMPARE(db.action(entry.value("id").toLongLong())->patternId, pid);
    QCOMPARE(db.pattern(pid)->total, 10); // acting alone is not a user verdict

    // Revoked: no more acting alone.
    QVERIFY(b.stopAutomation(pid));
    fstest::write(src, "pdf again");
    b.rescan();
    QVERIFY(waitIdle(b));
    QVERIFY(QFileInfo::exists(src));
    QCOMPARE(b.toTidy().size(), 1);

    // A pattern without enough examples cannot be granted.
    const qint64 young = db.recordPattern(QStringLiteral("png"), root + QStringLiteral("/Downloads"),
                                          root + QStringLiteral("/Pictures"));
    QVERIFY(!b.allowAutomation(young));
    QVERIFY(!db.isAuthorised(esheep::Action::MoveFile, QStringLiteral("pattern:%1").arg(young)));
}

void BackendTest::importNeedsApproval()
{
    const QString root = folder(QStringLiteral("import"));
    const QString loose = fstest::write(root + QStringLiteral("/b.pdf"), "pdf");
    const QString rulesFile = m_dir.filePath(QStringLiteral("rules.json"));
    fstest::write(rulesFile, R"({"version": 1, "rules": [
        {"name": "PDFs", "extensions": ["pdf"], "source": ".", "destination": "Documents"}]})");
    const QString badFile = m_dir.filePath(QStringLiteral("bad.json"));
    fstest::write(badFile, R"({"version": 1, "run": "calc.exe", "rules": [
        {"name": "x", "extensions": ["pdf"], "source": ".", "destination": "../out"}]})");
    Database db(QStringLiteral("be_import"));
    QVERIFY(db.open(path()));
    Backend b(&db);
    QVERIFY(b.setCharm(QStringLiteral("approve")));
    QVERIFY(b.addWatchedFolder(root));
    QVERIFY(waitIdle(b));
    QSignalSpy changed(&b, &Backend::importChanged);

    QVERIFY(b.importRules(QUrl::fromLocalFile(badFile).toString()));
    for (int i = 0; i < 50 && b.pendingImport().value("state") == QLatin1String("checking"); ++i) {
        changed.wait(100);
    }
    QCOMPARE(b.pendingImport().value("state").toString(), QStringLiteral("rejected"));
    QVERIFY(b.pendingImport().value("errors").toStringList().size() >= 2);
    QVERIFY(!b.approveImport());
    QVERIFY(db.patterns().isEmpty());
    bool gapNoted = false;
    for (const QVariant &g : b.gapLog()) {
        gapNoted = gapNoted || g.toMap().value("kind").toString() == QLatin1String("import_rejected");
    }
    QVERIFY(gapNoted);

    QVERIFY(b.importRules(rulesFile));
    for (int i = 0; i < 50 && b.pendingImport().value("state") == QLatin1String("checking"); ++i) {
        changed.wait(100);
    }
    QCOMPARE(b.pendingImport().value("state").toString(), QStringLiteral("ready"));
    QCOMPARE(b.pendingImport().value("matches").toInt(), 1);
    QVERIFY(db.patterns().isEmpty()); // nothing learned before approval
    QVERIFY(QFileInfo::exists(loose)); // and nothing moved

    b.cancelImport();
    QVERIFY(!b.approveImport());
    QVERIFY(db.patterns().isEmpty());

    QVERIFY(b.importRules(rulesFile));
    for (int i = 0; i < 50 && b.pendingImport().value("state") == QLatin1String("checking"); ++i) {
        changed.wait(100);
    }
    QVERIFY(b.approveImport());
    QCOMPARE(db.patterns().size(), 1);
    QCOMPARE(db.patterns().first().accepts, 1);
    QVERIFY(waitIdle(b));
    QVERIFY(QFileInfo::exists(loose)); // the rule asks first (score 0.67)
    QCOMPARE(b.toTidy().size(), 1);
}

void BackendTest::searchAndHandoff()
{
    Database db(QStringLiteral("be_search"));
    QVERIFY(db.open(path()));
    QVERIFY(db.recordMove(QStringLiteral("Moved holiday.jpg to Pictures"), QStringLiteral("a"), QStringLiteral("b")) > 0);
    QVERIFY(db.setSetting(QStringLiteral("ui.api_token"), QStringLiteral("hunter2")));
    Backend b(&db);
    QCOMPARE(b.search(QStringLiteral("holiday")).size(), 1);
    QCOMPARE(b.search(QStringLiteral("holiday pictures")).size(), 1);
    QVERIFY(b.search(QStringLiteral("holiday music")).isEmpty());
    QVERIFY(b.search(QStringLiteral("  ")).isEmpty());

    const QString written = b.writeHandoff();
    QVERIFY(!written.isEmpty());
    QFile f(written);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QString text = QString::fromUtf8(f.readAll());
    QVERIFY(text.startsWith(QStringLiteral("# eSheep handoff for Kiro")));
    QVERIFY(!text.contains(QStringLiteral("hunter2")));
}

namespace {
int indexOfName(const QVariantList &rows, const QString &name)
{
    for (int i = 0; i < rows.size(); ++i) {
        if (rows.at(i).toMap().value("name").toString() == name) {
            return i;
        }
    }
    return -1;
}
} // namespace

void BackendTest::learnsFromTheUsersOwnMove()
{
    // No pattern is inserted: everything is learned from the user's move.
    const QString root = folder(QStringLiteral("learn"));
    const QString a = fstest::write(root + QStringLiteral("/a.pdf"), "a");
    const QString b = fstest::write(root + QStringLiteral("/b.pdf"), "b");
    fstest::write(root + QStringLiteral("/notes.txt"), "n");
    const QString docs = folder(QStringLiteral("learn/Documents"));
    Database db(QStringLiteral("be_learn"));
    QVERIFY(db.open(path()));
    Backend be(&db);
    QVERIFY(be.setCharm(QStringLiteral("approve")));
    QVERIFY(waitIdle(be));
    QVERIFY(be.addWatchedFolder(root));
    QVERIFY(waitIdle(be));
    QVERIFY(db.patterns().isEmpty());
    QVERIFY(be.toTidy().isEmpty());
    QCOMPARE(be.looseFiles().size(), 3);
    const int ia = indexOfName(be.looseFiles(), QStringLiteral("a.pdf"));
    QVERIFY(ia >= 0);

    // 1. The user puts a.pdf in Documents.
    QSignalSpy said(&be, &Backend::petSay);
    QVERIFY(be.moveLooseFile(ia, QUrl::fromLocalFile(docs).toString()));
    QVERIFY(waitIdle(be));
    QVERIFY2(be.filesMessage().isEmpty(), qPrintable(be.filesMessage()));
    QVERIFY(!QFileInfo::exists(a));
    QVERIFY(QFileInfo::exists(docs + QStringLiteral("/a.pdf")));
    QVERIFY(said.count() >= 1);

    // 2. The pattern was learned, with the move as its first accept: 2/3, "ask".
    QCOMPARE(db.patterns().size(), 1);
    const esheep::FilePattern p = db.patterns().first();
    QCOMPARE(p.fileType, QStringLiteral("pdf"));
    QCOMPARE(p.sourceFolder, root);
    QCOMPARE(p.destinationFolder, docs);
    QCOMPARE(p.accepts, 1);
    QCOMPARE(p.total, 1);
    const qint64 manualMove = be.activityLog().first().toMap().value("id").toLongLong();
    QCOMPARE(db.action(manualMove)->patternId, p.id);
    QCOMPARE(be.learnedPatterns().first().toMap().value("verdict").toString(), QStringLiteral("ask"));

    // 3. The matching file is now in Ready to tidy, with its score.
    QCOMPARE(be.toTidy().size(), 1);
    QVariantMap group = be.toTidy().first().toMap();
    QCOMPARE(group.value("desc").toString(), QStringLiteral("1 pdf file"));
    QCOMPARE(group.value("paths").toStringList(), QStringList{b});
    const double first = group.value("score").toDouble();
    QVERIFY(qAbs(first - 2.0 / 3.0) < 1e-9);
    QCOMPARE(indexOfName(be.looseFiles(), QStringLiteral("b.pdf")), -1); // no longer loose
    QVERIFY(indexOfName(be.looseFiles(), QStringLiteral("notes.txt")) >= 0);

    // 4. Accept (Tidy) raises the score.
    QVERIFY(be.tidyGroup(0));
    QVERIFY(waitIdle(be));
    QVERIFY(QFileInfo::exists(docs + QStringLiteral("/b.pdf")));
    QCOMPARE(db.pattern(p.id)->accepts, 2);
    QCOMPARE(db.pattern(p.id)->total, 2);
    const double accepted = esheep::PreferenceEngine::score(2, 2);
    QVERIFY(accepted > first);
    QCOMPARE(db.pattern(p.id)->confidence, accepted);

    // 5. Undo lowers it; b.pdf is back and offered again at the lower score.
    const qint64 tidyMove = be.activityLog().first().toMap().value("id").toLongLong();
    QVERIFY(be.undoAction(tidyMove));
    QVERIFY(waitIdle(be));
    QVERIFY(QFileInfo::exists(b));
    QCOMPARE(db.pattern(p.id)->total, 3);
    QVERIFY(db.pattern(p.id)->confidence < accepted);
    QCOMPARE(be.toTidy().size(), 1);
    QVERIFY(qAbs(be.toTidy().first().toMap().value("score").toDouble() - 0.6) < 1e-9);

    // 6. Undoing the user's own first move is a correction too: 3/6 = 0.5,
    // below the ask threshold, so nothing is suggested any more.
    QVERIFY(be.undoAction(manualMove));
    QVERIFY(waitIdle(be));
    QVERIFY(QFileInfo::exists(a));
    QCOMPARE(db.pattern(p.id)->total, 4);
    QCOMPARE(db.pattern(p.id)->confidence, 0.5);
    QVERIFY(be.toTidy().isEmpty());
}

void BackendTest::learningRespectsLimits()
{
    const QString root = folder(QStringLiteral("limits"));
    const QString a = fstest::write(root + QStringLiteral("/a.pdf"), "a");
    const QString docs = folder(QStringLiteral("limits/Documents"));
    const QString review = folder(QStringLiteral("limits/eSheep Review"));
    const QString outside = folder(QStringLiteral("elsewhere"));
    Database db(QStringLiteral("be_limits"));
    QVERIFY(db.open(path()));
    Backend be(&db);
    QVERIFY(waitIdle(be));
    QVERIFY(be.addWatchedFolder(root));
    QVERIFY(waitIdle(be));
    QCOMPARE(be.looseFiles().size(), 1);

    // Bad destinations are refused before anything runs.
    QVERIFY(!be.moveLooseFile(0, outside));
    QVERIFY(!be.filesMessage().isEmpty());
    QVERIFY(!be.moveLooseFile(0, review));
    QVERIFY(!be.moveLooseFile(0, root + QStringLiteral("/missing")));
    QVERIFY(!be.moveLooseFile(5, docs));

    // Observe: the policy refuses the move, and nothing is learned.
    QCOMPARE(be.charm(), QStringLiteral("observe"));
    QVERIFY(be.moveLooseFile(0, docs));
    QVERIFY(waitIdle(be));
    QVERIFY(QFileInfo::exists(a));
    QVERIFY(!be.filesMessage().isEmpty());
    QVERIFY(db.patterns().isEmpty());

    // "Learn from moves" off: the file moves, but no pattern is recorded.
    QVERIFY(be.setSetting(QStringLiteral("learn_from_moves"), false));
    QVERIFY(be.setCharm(QStringLiteral("approve")));
    QVERIFY(waitIdle(be));
    QVERIFY(be.moveLooseFile(0, docs));
    QVERIFY(waitIdle(be));
    QVERIFY(QFileInfo::exists(docs + QStringLiteral("/a.pdf")));
    QVERIFY(db.patterns().isEmpty());
    QCOMPARE(db.action(be.activityLog().first().toMap().value("id").toLongLong())->patternId, qint64(-1));
}

void BackendTest::monitorsFillTheSystemAndSecurityPages()
{
    const QString root = folder(QStringLiteral("monitors"));
    const QString trick = fstest::write(root + QStringLiteral("/Downloads/invoice.pdf.exe"), "MZ");
    const QString setup = fstest::write(root + QStringLiteral("/Downloads/setup.exe"), "MZ");
    fstest::write(root + QStringLiteral("/photo.jpg"), "picture");
    Database db(QStringLiteral("be_monitors"));
    QVERIFY(db.open(path()));
    Backend be(&db);
    QVERIFY(waitIdle(be));
    // Even with no watched folders, the system drive is checked.
    QVERIFY(be.healthScore() >= 0);
    QVERIFY(!be.storage().value("freeText").toString().isEmpty());
    QVERIFY(be.flaggedItems().isEmpty());

    QSignalSpy said(&be, &Backend::petSay);
    QVERIFY(be.addWatchedFolder(root));
    QVERIFY(waitIdle(be));
    QCOMPARE(be.flaggedItems().size(), 2);
    QVERIFY(said.count() >= 1); // the pet mentions it
    QVERIFY(!be.storageBreakdown().isEmpty());
    QVERIFY(!be.statusRows().isEmpty());
    QVERIFY(!be.noticed().isEmpty());
    QVERIFY(!be.suggestions().isEmpty());
    // Every suggestion says where "Let me help" goes: Security is page 4 and
    // the flagged-file suggestion is the one that was just added.
    bool toSecurity = false;
    for (const QVariant &s : be.suggestions()) {
        QVERIFY2(s.toMap().contains("page"), qPrintable(s.toMap().value("text").toString()));
        toSecurity = toSecurity || (s.toMap().value("text").toString() == QLatin1String("Have a look at Security.")
                                    && s.toMap().value("page").toInt() == 4);
    }
    QVERIFY(toSecurity);
    int trickIndex = -1, setupIndex = -1;
    for (int i = 0; i < be.flaggedItems().size(); ++i) {
        const QString name = be.flaggedItems().at(i).toMap().value("name").toString();
        (name == QLatin1String("invoice.pdf.exe") ? trickIndex : setupIndex) = i;
    }
    QVERIFY(trickIndex >= 0 && setupIndex >= 0);
    QCOMPARE(be.flaggedItems().at(trickIndex).toMap().value("severity").toString(), QStringLiteral("rose"));

    // "Leave it" is remembered across scans.
    QVERIFY(be.dismissFlag(setupIndex));
    QCOMPARE(be.flaggedItems().size(), 1);
    be.rescan();
    QVERIFY(waitIdle(be));
    QCOMPARE(be.flaggedItems().size(), 1);
    QVERIFY(QFileInfo::exists(setup)); // dismissing moves nothing

    // "Set aside" needs a level that allows moves, then it can be undone.
    QVERIFY(be.setAsideFlag(0));
    QVERIFY(waitIdle(be));
    QVERIFY(QFileInfo::exists(trick)); // Observe: refused
    QVERIFY(!be.filesMessage().isEmpty());
    QVERIFY(be.setCharm(QStringLiteral("approve")));
    QVERIFY(waitIdle(be));
    QVERIFY(be.setAsideFlag(0));
    QVERIFY(waitIdle(be));
    QVERIFY(!QFileInfo::exists(trick));
    QVERIFY(QFileInfo::exists(root + QStringLiteral("/eSheep Review/invoice.pdf.exe")));
    QVERIFY(be.flaggedItems().isEmpty()); // the review folder is not scanned
    QCOMPARE(be.activitySummary(), (QVariantList{QStringLiteral("Set aside 1 file for review")}));
    QVERIFY(be.undoAction(be.activityLog().first().toMap().value("id").toLongLong()));
    QVERIFY(waitIdle(be));
    QVERIFY(QFileInfo::exists(trick));
    QCOMPARE(be.flaggedItems().size(), 1);
}

void BackendTest::editingAPatternRule()
{
    const QString root = folder(QStringLiteral("edit"));
    const QString docs = folder(QStringLiteral("edit/Documents"));
    const QString papers = folder(QStringLiteral("edit/Papers"));
    const QString review = folder(QStringLiteral("edit/eSheep Review"));
    const QString outside = folder(QStringLiteral("edit-outside"));
    const QString src = fstest::write(root + QStringLiteral("/a.docx"), "d");
    Database db(QStringLiteral("be_edit"));
    QVERIFY(db.open(path()));
    const qint64 pid = db.recordPattern(QStringLiteral("pdf"), root, docs);
    for (int i = 0; i < 10; ++i) {
        QVERIFY(esheep::PreferenceEngine::recordOutcome(&db, pid, true)); // 11/12: may act
    }
    QVERIFY(db.grantPermission(esheep::Action::MoveFile, QStringLiteral("pattern:%1").arg(pid)) > 0);
    Backend be(&db);
    QVERIFY(waitIdle(be));
    QVERIFY(be.addWatchedFolder(root));
    QVERIFY(waitIdle(be));

    // Refused: each leaves the rule as it was and says why.
    QVERIFY(!be.setPatternRule(pid, QStringLiteral("docx"), outside));
    QVERIFY(be.learningMessage().contains(QStringLiteral("outside")));
    QVERIFY(!be.setPatternRule(pid, QStringLiteral("docx"), review));
    QVERIFY(be.learningMessage().contains(QStringLiteral("review")));
    QVERIFY(!be.setPatternRule(pid, QStringLiteral("docx"), root + QStringLiteral("/missing")));
    QVERIFY(!be.setPatternRule(pid, QStringLiteral("tar.gz"), papers));
    QVERIFY(!be.setPatternRule(pid, QStringLiteral("docx"), root)); // its own source folder
    QVERIFY(!be.setPatternRule(12345, QStringLiteral("docx"), papers));
    QCOMPARE(db.pattern(pid)->fileType, QStringLiteral("pdf"));
    QCOMPARE(db.pattern(pid)->destinationFolder, docs);

    // Saved: the type is normalised, a file: URL works, counts are kept.
    QVERIFY(be.setCharm(QStringLiteral("automate")));
    QVERIFY(waitIdle(be));
    QVERIFY(be.setPatternRule(pid, QStringLiteral("  .DOCX "), QUrl::fromLocalFile(papers).toString()));
    QVERIFY(waitIdle(be));
    QCOMPARE(db.pattern(pid)->fileType, QStringLiteral("docx"));
    QCOMPARE(db.pattern(pid)->destinationFolder, papers);
    QCOMPARE(db.pattern(pid)->accepts, 10);
    QCOMPARE(db.pattern(pid)->total, 10);
    QCOMPARE(be.learnedPatterns().first().toMap().value("type").toString(), QStringLiteral("docx"));

    // Approval after an edit: the grant is gone, so at Automate the edited
    // rule only asks; nothing moves on its own.
    QVERIFY(!db.isAuthorised(esheep::Action::MoveFile, QStringLiteral("pattern:%1").arg(pid)));
    QVERIFY(QFileInfo::exists(src));
    QCOMPARE(be.toTidy().size(), 1);
    QCOMPARE(be.learnedPatterns().first().toMap().value("verdict").toString(), QStringLiteral("ask"));
    // Once allowed again, it acts.
    QVERIFY(be.allowAutomation(pid));
    QVERIFY(waitIdle(be));
    QVERIFY(!QFileInfo::exists(src));
    QVERIFY(QFileInfo::exists(papers + QStringLiteral("/a.docx")));
}

void BackendTest::learningGraphFollowsTheDatabase()
{
    const QString root = folder(QStringLiteral("graph"));
    const QString docs = folder(QStringLiteral("graph/Documents"));
    fstest::write(root + QStringLiteral("/loose.zip"), "z");
    Database db(QStringLiteral("be_graph"));
    QVERIFY(db.open(path()));
    const qint64 pid = db.recordPattern(QStringLiteral("pdf"), root, docs);
    Backend be(&db);
    const auto ids = [&be](const char *list) {
        QStringList out;
        for (const QVariant &v : be.learningGraph().value(QLatin1String(list)).toList()) {
            out << v.toMap().value("id").toString();
        }
        return out;
    };
    QCOMPARE(ids("nodes").size(), 3);
    QVERIFY(ids("nodes").contains(QStringLiteral("type:pdf")));
    QCOMPARE(ids("edges").size(), 2);

    // A scan notes a gap for the loose .zip; the map picks it up.
    QSignalSpy changed(&be, &Backend::memoryChanged);
    QVERIFY(waitIdle(be));
    QVERIFY(be.addWatchedFolder(root));
    QVERIFY(waitIdle(be));
    QVERIFY(changed.count() >= 1);
    bool gapNode = false;
    for (const QVariant &v : be.learningGraph().value("nodes").toList()) {
        const QVariantMap n = v.toMap();
        gapNode = gapNode || (n.value("kind") == QLatin1String("gap") && n.value("label") == QLatin1String(".zip"));
    }
    QVERIFY(gapNode);

    // Forgetting the pattern takes its folders and type off the map.
    QVERIFY(be.forgetPattern(pid));
    QVERIFY(!ids("nodes").contains(QStringLiteral("type:pdf")));
    QVERIFY(!ids("nodes").contains(QStringLiteral("folder:") + docs));
}

void BackendTest::helpOptionsRankWhatTheScanFound()
{
    const QString root = folder(QStringLiteral("help"));
    const QString docs = folder(QStringLiteral("help/Documents"));
    fstest::write(root + QStringLiteral("/Downloads/setup.exe"), "MZ");      // a warning
    fstest::write(root + QStringLiteral("/a.pdf"), "a");                     // ready to tidy
    fstest::write(root + QStringLiteral("/b.pdf"), "b");
    fstest::write(root + QStringLiteral("/notes.txt"), "n");                 // loose
    Database db(QStringLiteral("be_help"));
    QVERIFY(db.open(path()));
    const qint64 pid = db.recordPattern(QStringLiteral("pdf"), root, docs);
    QVERIFY(esheep::PreferenceEngine::recordOutcome(&db, pid, true)); // 0.67: ask
    Backend be(&db);
    QVERIFY(be.setCharm(QStringLiteral("approve")));
    QVERIFY(waitIdle(be));
    // No folders: at most a drive warning, which depends on this machine.
    for (const QVariant &v : be.helpOptions()) {
        QCOMPARE(v.toMap().value("kind").toString(), QStringLiteral("space"));
    }

    QVERIFY(be.addWatchedFolder(root));
    QVERIFY(waitIdle(be));
    QStringList kinds, texts, keys;
    for (const QVariant &v : be.helpOptions()) {
        const QVariantMap m = v.toMap();
        if (m.value("kind") == QLatin1String("space")) {
            continue; // real free space; ranked second when present
        }
        kinds << m.value("kind").toString();
        texts << m.value("text").toString();
        keys << m.value("key").toString();
    }
    QCOMPARE(kinds, (QStringList{"security", "tidy", "loose"}));
    QCOMPARE(texts.at(0), QStringLiteral("setup.exe looks suspicious. Want a look?"));
    QCOMPARE(texts.at(1), QStringLiteral("Move 2 .pdf files to Documents?"));
    QCOMPARE(texts.at(2), QStringLiteral("I don't know where notes.txt goes. Show me?"));
    QCOMPARE(keys.at(1), QStringLiteral("tidy:%1").arg(pid));

    // Re-checking: once the files are tidied, that item is gone.
    QVERIFY(be.tidyGroup(0));
    QVERIFY(waitIdle(be));
    QStringList after;
    for (const QVariant &v : be.helpOptions()) {
        after << v.toMap().value("key").toString();
    }
    QVERIFY(!after.contains(keys.at(1)));
    QVERIFY(after.contains(keys.at(0)));
}

void BackendTest::petSayFollowsSpeechBubbles()
{
    Database db(QStringLiteral("be_say"));
    QVERIFY(db.open(path()));
    Backend b(&db);
    QSignalSpy said(&b, &Backend::petSay);
    QVERIFY(!b.writeHandoff().isEmpty());
    QCOMPARE(said.count(), 1);
    QVERIFY(b.setSetting(QStringLiteral("speech_bubbles"), false));
    QVERIFY(!b.writeHandoff().isEmpty());
    QCOMPARE(said.count(), 1); // silent while speech bubbles are off
}

void BackendTest::duplicatesRespectThePrivacySetting()
{
    const QString root = folder(QStringLiteral("dups"));
    const QString original = fstest::write(root + QStringLiteral("/a.jpg"), "same picture");
    const QString copy = fstest::write(root + QStringLiteral("/a copy.jpg"), "same picture");
    // The detector keeps the oldest file. Written in the same instant, the tie
    // would go to "a copy.jpg" by path, so make the original clearly older.
    {
        QFile f(original);
        QVERIFY(f.open(QIODevice::ReadWrite));
        QVERIFY(f.setFileTime(QDateTime::currentDateTime().addDays(-1), QFileDevice::FileModificationTime));
    }
    Database db(QStringLiteral("be_dups"));
    QVERIFY(db.open(path()));
    Backend b(&db);
    QVERIFY(waitIdle(b));
    QVERIFY(b.addWatchedFolder(root));
    QVERIFY(waitIdle(b));
    QVERIFY(b.duplicateCheckOff());       // "Never read file contents" is on by default
    QVERIFY(b.duplicates().isEmpty());    // so nothing was hashed
    QVERIFY(b.setSetting(QStringLiteral("never_read_contents"), false));
    QVERIFY(waitIdle(b));
    QVERIFY(!b.duplicateCheckOff());
    QCOMPARE(b.duplicates().size(), 1);
    QCOMPARE(b.duplicates().first().toMap().value("size").toString().isEmpty(), false);

    // Observe denies moves: the copy stays put and the reason is shown.
    QVERIFY(b.setAsideDuplicates(0));
    QVERIFY(waitIdle(b));
    QVERIFY(QFileInfo::exists(copy));
    QVERIFY(!b.filesMessage().isEmpty());

    QVERIFY(b.setCharm(QStringLiteral("approve")));
    QVERIFY(waitIdle(b)); // a new level starts a rescan
    QVERIFY(b.setAsideDuplicates(0));
    QVERIFY(waitIdle(b));
    QVERIFY(!QFileInfo::exists(copy));
    QCOMPARE(esheep::FileScanner::scan({root}).files.size(), 1); // the review folder is not scanned
    QVERIFY(QDir(root + QStringLiteral("/eSheep Review")).entryList(QDir::Files).size() == 1);
    QVERIFY(b.duplicates().isEmpty());

    // "Keep both" hides a duplicate for the session without moving anything.
    const QString third = fstest::write(root + QStringLiteral("/b.txt"), "twin");
    fstest::write(root + QStringLiteral("/b2.txt"), "twin");
    b.rescan();
    QVERIFY(waitIdle(b));
    QCOMPARE(b.duplicates().size(), 1);
    QVERIFY(b.keepBoth(0));
    QVERIFY(b.duplicates().isEmpty());
    QVERIFY(QFileInfo::exists(third));
}

void BackendTest::refusesBadWatchedFolders()
{
    Backend b(nullptr);
    QVERIFY(!b.addWatchedFolder(QDir::rootPath()));
    QVERIFY(!b.addWatchedFolder(m_dir.filePath(QStringLiteral("does-not-exist"))));
    QVERIFY(!b.filesMessage().isEmpty());
    QVERIFY(b.watchedFolders().isEmpty());
}

void BackendTest::cleanup()
{
    qunsetenv("FAKE_KIRO_MODE");
    qunsetenv("FAKE_KIRO_LOG");
}

void BackendTest::kiroIsBlockedWhileKeepLocalIsOn()
{
    const QString called = m_dir.filePath(QStringLiteral("kiro-called.log"));
    qputenv("FAKE_KIRO_LOG", called.toUtf8());
    Database db(QStringLiteral("be_kiro_local"));
    QVERIFY(db.open(path()));
    Backend b(&db);
    b.setKiroProgram(QStringLiteral(FAKE_KIRO_PATH));
    QCOMPARE(b.kiro().value("state").toString(), QStringLiteral("idle"));
    QVERIFY(b.settings().value("keep_local").toBool()); // the default
    QSignalSpy changed(&b, &Backend::kiroChanged);
    QVERIFY(!b.askKiro());
    QCOMPARE(b.kiro().value("state").toString(), QStringLiteral("blocked"));
    QVERIFY(b.kiro().value("message").toString().contains(QStringLiteral("Keep everything on this machine")));
    QVERIFY(!changed.isEmpty());
    QTest::qWait(200);
    QVERIFY(!QFileInfo::exists(called)); // Kiro was never started
}

void BackendTest::kiroNotInstalledShowsHowToInstall()
{
    Database db(QStringLiteral("be_kiro_missing"));
    QVERIFY(db.open(path()));
    Backend b(&db);
    QVERIFY(b.setSetting(QStringLiteral("keep_local"), false));
    b.setKiroProgram(m_dir.filePath(QStringLiteral("no-such-kiro-cli.exe")));
    QVERIFY(!b.askKiro());
    const QVariantMap k = b.kiro();
    QCOMPARE(k.value("state").toString(), QStringLiteral("notInstalled"));
    QVERIFY(k.value("message").toString().contains(QStringLiteral("isn't installed")));
    QVERIFY(k.value("message").toString().contains(QStringLiteral("cli.kiro.dev/install.ps1")));
    QCOMPARE(k.value("installCommand").toString(), QStringLiteral("irm 'https://cli.kiro.dev/install.ps1' | iex"));
    QCOMPARE(k.value("installPage").toString(), QStringLiteral("https://kiro.dev/downloads/"));
}

void BackendTest::kiroRulesStillNeedApproval()
{
    const QString root = folder(QStringLiteral("kiro"));
    const QString loose = fstest::write(root + QStringLiteral("/b.pdf"), "pdf");
    const QString called = m_dir.filePath(QStringLiteral("kiro-ok.log"));
    qputenv("FAKE_KIRO_LOG", called.toUtf8());
    qputenv("FAKE_KIRO_MODE", "ok");
    Database db(QStringLiteral("be_kiro_ok"));
    QVERIFY(db.open(path()));
    Backend b(&db);
    QVERIFY(b.setCharm(QStringLiteral("approve")));
    QVERIFY(b.addWatchedFolder(root));
    QVERIFY(waitIdle(b));
    QVERIFY(b.setSetting(QStringLiteral("keep_local"), false));
    b.setKiroProgram(QStringLiteral(FAKE_KIRO_PATH));

    QStringList seen;
    connect(&b, &Backend::kiroChanged, this, [&]() { seen << b.kiro().value("state").toString(); });
    QVERIFY(b.askKiro());
    // Starting a program can finish at once on Windows, so it may already be working.
    const QString first = b.kiro().value("state").toString();
    QVERIFY2(first == QLatin1String("starting") || first == QLatin1String("working"), qPrintable(first));
    QVERIFY(b.kiro().value("message").toString().contains(QStringLiteral("Kiro is ")));
    QTRY_COMPARE_WITH_TIMEOUT(b.pendingImport().value("state").toString(), QStringLiteral("ready"), 30000);

    const QVariantMap k = b.kiro();
    QCOMPARE(k.value("state").toString(), QStringLiteral("done"));
    QCOMPARE(k.value("ruleCount").toInt(), 1);
    QVERIFY(k.value("explanation").toString().contains(QStringLiteral("PDFs in Downloads")));
    QVERIFY(!k.value("explanation").toString().contains(QStringLiteral("BEGIN RULES")));
    QVERIFY(seen.contains(QStringLiteral("starting")));
    QVERIFY(seen.contains(QStringLiteral("working")));
    QCOMPARE(b.pendingImport().value("matches").toInt(), 1);
    // The prompt carried the data, and the steering file was put where Kiro starts.
    QFile log(called);
    QVERIFY(log.open(QIODevice::ReadOnly));
    QVERIFY(QString::fromUtf8(log.readAll()).contains(QStringLiteral("stdin-has-data-marker: 1")));
    QVERIFY(QFileInfo::exists(QFileInfo(db.path()).absolutePath() + QStringLiteral("/kiro-workspace/.kiro/steering/esheep-rules.md")));

    // Kiro only suggested. Nothing is learned and nothing moved until the user approves.
    QVERIFY(db.patterns().isEmpty());
    QVERIFY(QFileInfo::exists(loose));
    b.cancelImport();
    QVERIFY(db.patterns().isEmpty());
    QVERIFY(b.askKiro());
    QTRY_COMPARE_WITH_TIMEOUT(b.pendingImport().value("state").toString(), QStringLiteral("ready"), 30000);
    QVERIFY(b.approveImport());
    QCOMPARE(db.patterns().size(), 1);
    QVERIFY(QFileInfo::exists(loose)); // approving teaches a rule; it does not move files by itself
}

void BackendTest::kiroFailuresChangeNothing()
{
    const QString root = folder(QStringLiteral("kiro-fail"));
    fstest::write(root + QStringLiteral("/b.pdf"), "pdf");
    Database db(QStringLiteral("be_kiro_fail"));
    QVERIFY(db.open(path()));
    Backend b(&db);
    QVERIFY(b.addWatchedFolder(root));
    QVERIFY(waitIdle(b));
    QVERIFY(b.setSetting(QStringLiteral("keep_local"), false));
    b.setKiroProgram(QStringLiteral(FAKE_KIRO_PATH));

    struct Case { const char *mode; const char *state; const char *text; };
    const Case cases[] = {
        {"login", "failed", "sign in"},
        {"fail", "failed", "couldn't answer"},
        {"noblock", "failed", "without a list of rules"},
        {"badjson", "failed", "form I can read"},
        {"cutoff", "failed", "cut off"},
        {"norules", "done", "doesn't have any rules"},
    };
    for (const Case &c : cases) {
        qputenv("FAKE_KIRO_MODE", c.mode);
        QVERIFY2(b.askKiro(), c.mode);
        QTRY_VERIFY_WITH_TIMEOUT(!b.kiro().value("state").toString().isEmpty()
                                     && b.kiro().value("state").toString() != QLatin1String("starting")
                                     && b.kiro().value("state").toString() != QLatin1String("working"),
                                 20000);
        QVERIFY2(b.kiro().value("state").toString() == QLatin1String(c.state), c.mode);
        QVERIFY2(b.kiro().value("message").toString().contains(QLatin1String(c.text)), c.mode);
        QCOMPARE(b.pendingImport().value("state").toString(), QStringLiteral("none"));
        QVERIFY(db.patterns().isEmpty());
    }
    // Valid JSON that breaks the importer's rules is refused, with the reasons shown.
    qputenv("FAKE_KIRO_MODE", "unsafe");
    QVERIFY(b.askKiro());
    QTRY_COMPARE_WITH_TIMEOUT(b.pendingImport().value("state").toString(), QStringLiteral("rejected"), 30000);
    QVERIFY(!b.approveImport());
    QVERIFY(db.patterns().isEmpty());
}

QTEST_GUILESS_MAIN(BackendTest)
#include "tst_backend.moc"
