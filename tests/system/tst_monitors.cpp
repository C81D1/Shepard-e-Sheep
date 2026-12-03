// Phase 8: SystemMonitor, SecurityMonitor, PatternLearner and BackgroundService.
#include "core/BackgroundService.h"
#include "filesystem/FileScanner.h"
#include "intelligence/PatternLearner.h"
#include "memory/Database.h"
#include "security/SecurityMonitor.h"
#include "system/SystemMonitor.h"
#include "../filesystem/fs_test_helpers.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace esheep;

namespace {

ScannedFile file(const QString &folder, const QString &name, qint64 size = 10)
{
    ScannedFile f;
    f.folder = folder;
    f.fileName = name;
    f.path = folder + QLatin1Char('/') + name;
    f.fileType = QFileInfo(name).suffix().toLower();
    f.size = size;
    return f;
}

DriveInfo drive(qint64 total, qint64 free)
{
    return DriveInfo{QStringLiteral("C:/"), QStringLiteral("C:"), total, free};
}

QStringList texts(const QVariantList &rows, const char *key)
{
    QStringList out;
    for (const QVariant &v : rows) {
        out << v.toMap().value(QLatin1String(key)).toString();
    }
    return out;
}

constexpr qint64 GB = 1024LL * 1024 * 1024;

} // namespace

class MonitorsTest : public QObject
{
    Q_OBJECT

private slots:
    void categories();
    void healthyDrive();
    void lowAndTightSpace();
    void breakdownAndBigFiles();
    void startupProgramsAreCounted();
    void flagsLowerTheScore();
    void realDrivesAndStartupAreReadable();
    void flagsDisguisedPrograms();
    void flagsBackwardsNames();
    void flagsProgramsInDownloads();
    void leavesOrdinaryFilesAlone();
    void dismissedFlagsStayHidden();
    void readsWindowsDownloadMark();
    void patternLearnerRecordsAMove();
    void backgroundServiceTicks();
};

void MonitorsTest::categories()
{
    QCOMPARE(SystemMonitor::category(QStringLiteral("JPG")), QStringLiteral("Pictures"));
    QCOMPARE(SystemMonitor::category(QStringLiteral("pdf")), QStringLiteral("Documents"));
    QCOMPARE(SystemMonitor::category(QStringLiteral("mp3")), QStringLiteral("Music"));
    QCOMPARE(SystemMonitor::category(QStringLiteral("mkv")), QStringLiteral("Videos"));
    QCOMPARE(SystemMonitor::category(QStringLiteral("zip")), QStringLiteral("Archives"));
    QCOMPARE(SystemMonitor::category(QStringLiteral("exe")), QStringLiteral("Programs"));
    QCOMPARE(SystemMonitor::category(QStringLiteral("xyz")), QStringLiteral("Other"));
    QCOMPARE(SystemMonitor::category(QString()), QStringLiteral("Other"));
}

void MonitorsTest::healthyDrive()
{
    const SystemReport r = SystemMonitor::build({drive(100 * GB, 60 * GB)}, {}, {}, 1, 0);
    QCOMPARE(r.healthScore, 100);
    QVERIFY(!r.lowSpace);
    QCOMPARE(r.storage.value("freeText").toString(), QStringLiteral("60.0 GB free on C:"));
    QCOMPARE(r.storage.value("usedText").toString(), QStringLiteral("40.0 GB used of 100.0 GB"));
    QCOMPARE(r.storage.value("usedFraction").toDouble(), 0.4);
    QVERIFY(texts(r.healthNotes, "text").contains(QStringLiteral("C: has plenty of room: 60% free.")));
    QVERIFY(texts(r.statusRows, "label").contains(QStringLiteral("Free space")));
    QVERIFY(r.storageBreakdown.isEmpty()); // no files: nothing invented
}

void MonitorsTest::lowAndTightSpace()
{
    const SystemReport low = SystemMonitor::build({drive(100 * GB, 5 * GB)}, {}, {}, 1, 0);
    QVERIFY(low.lowSpace);
    QCOMPARE(low.healthScore, 65);
    QCOMPARE(low.healthNotes.first().toMap().value("tone").toString(), QStringLiteral("rose"));

    const SystemReport tight = SystemMonitor::build({drive(100 * GB, 15 * GB)}, {}, {}, 1, 0);
    QVERIFY(!tight.lowSpace);
    QCOMPARE(tight.healthScore, 85);

    // The fullest drive is the one reported.
    const SystemReport two = SystemMonitor::build(
        {drive(100 * GB, 90 * GB), DriveInfo{QStringLiteral("D:/"), QStringLiteral("D:"), 100 * GB, 5 * GB}}, {}, {}, 2, 0);
    QVERIFY(two.storage.value("freeText").toString().endsWith(QStringLiteral("on D:")));
}

void MonitorsTest::breakdownAndBigFiles()
{
    const QString f = QStringLiteral("C:/u/Downloads");
    const SystemReport r = SystemMonitor::build(
        {drive(100 * GB, 50 * GB)},
        {file(f, QStringLiteral("a.jpg"), 2 * GB), file(f, QStringLiteral("b.png"), GB), file(f, QStringLiteral("c.pdf"), 10),
         file(f, QStringLiteral("small.iso"), 50)},
        {}, 1, 0);
    QCOMPARE(r.storageBreakdown.size(), 3);
    QCOMPARE(r.storageBreakdown.first().toMap().value("label").toString(), QStringLiteral("Pictures (2 files)"));
    QCOMPARE(r.storageBreakdown.first().toMap().value("value").toString(), QStringLiteral("3.0 GB"));
    const QStringList notes = texts(r.healthNotes, "text");
    QVERIFY(notes.contains(QStringLiteral("Big file: a.jpg (2.0 GB) in Downloads")));
    QVERIFY(notes.contains(QStringLiteral("Big file: b.png (1.0 GB) in Downloads")));
    QVERIFY(!notes.join(' ').contains(QStringLiteral("c.pdf"))); // only 100 MB or more
}

void MonitorsTest::startupProgramsAreCounted()
{
    QList<StartupEntry> few{{QStringLiteral("OneDrive"), QStringLiteral("x"), QStringLiteral("you")}};
    const SystemReport r = SystemMonitor::build({drive(100 * GB, 60 * GB)}, {}, few, 0, 0);
    QCOMPARE(r.healthScore, 100);
    QCOMPARE(r.startupApps.size(), 1);
    QVERIFY(texts(r.healthNotes, "text").contains(QStringLiteral("1 program set to start with Windows: OneDrive.")));
    QList<StartupEntry> many;
    for (int i = 0; i < 9; ++i) {
        many << StartupEntry{QStringLiteral("App%1").arg(i), QStringLiteral("x"), QStringLiteral("everyone")};
    }
    const SystemReport m = SystemMonitor::build({drive(100 * GB, 60 * GB)}, {}, many, 0, 0);
    QCOMPARE(m.healthScore, 90);
    QVERIFY(texts(m.healthNotes, "text").last().contains(QStringLiteral("and 5 more")));
}

void MonitorsTest::flagsLowerTheScore()
{
    QCOMPARE(SystemMonitor::build({drive(100 * GB, 60 * GB)}, {}, {}, 1, 2).healthScore, 90);
    QCOMPARE(SystemMonitor::build({drive(100 * GB, 60 * GB)}, {}, {}, 1, 10).healthScore, 80); // capped at -20
    QCOMPARE(SystemMonitor::build({drive(100 * GB, 5 * GB)}, {}, QList<StartupEntry>(9), 1, 10).healthScore, 35);
}

void MonitorsTest::realDrivesAndStartupAreReadable()
{
    QTemporaryDir dir;
    const QList<DriveInfo> drives = SystemMonitor::drivesFor({dir.path()});
    QCOMPARE(drives.size(), 1);
    QVERIFY(drives.first().total > 0);
    QVERIFY(drives.first().free <= drives.first().total);
    QVERIFY(!SystemMonitor::drivesFor({}).isEmpty()); // the system drive
    for (const StartupEntry &e : SystemMonitor::startupEntries()) { // read only; may be empty
        QVERIFY(!e.name.isEmpty());
        QVERIFY(e.scope == QLatin1String("you") || e.scope == QLatin1String("everyone"));
    }
}

void MonitorsTest::flagsDisguisedPrograms()
{
    const QString f = QStringLiteral("C:/u/Documents");
    const QList<SecurityFlag> flags = SecurityMonitor::check(
        {file(f, QStringLiteral("invoice.pdf.exe")), file(f, QStringLiteral("photo.JPG   .scr")),
         file(f, QStringLiteral("report.final.exe"))});
    QCOMPARE(flags.size(), 2);
    QCOMPARE(flags[0].reason, QStringLiteral("A .pdf that is really a .exe"));
    QCOMPARE(flags[0].severity, QStringLiteral("rose"));
    QCOMPARE(flags[1].reason, QStringLiteral("A .jpg that is really a .scr"));
}

void MonitorsTest::flagsBackwardsNames()
{
    const QString name = QStringLiteral("holiday") + QChar(0x202E) + QStringLiteral("gpj.exe");
    const QList<SecurityFlag> flags = SecurityMonitor::check({file(QStringLiteral("C:/u"), name)});
    QCOMPARE(flags.size(), 1);
    QCOMPARE(flags.first().severity, QStringLiteral("rose"));
}

void MonitorsTest::flagsProgramsInDownloads()
{
    const QList<SecurityFlag> flags = SecurityMonitor::check(
        {file(QStringLiteral("C:/u/Downloads"), QStringLiteral("setup.exe")),
         file(QStringLiteral("C:/u/downloads/sub"), QStringLiteral("run.ps1"))});
    QCOMPARE(flags.size(), 2);
    QCOMPARE(flags[0].reason, QStringLiteral("A program in Downloads"));
    QCOMPARE(flags[0].severity, QStringLiteral("wheat"));
}

void MonitorsTest::leavesOrdinaryFilesAlone()
{
    const QList<SecurityFlag> flags = SecurityMonitor::check(
        {file(QStringLiteral("C:/u/Downloads"), QStringLiteral("report.pdf")),
         file(QStringLiteral("C:/u/Downloads"), QStringLiteral("photo.jpg")),
         file(QStringLiteral("C:/u/Tools"), QStringLiteral("tool.exe")), // a program, but not downloaded
         file(QStringLiteral("C:/u/Downloads"), QStringLiteral("archive.tar.gz"))});
    QVERIFY(flags.isEmpty());
    QVERIFY(SecurityMonitor::isRunnable(QStringLiteral("EXE")));
    QVERIFY(!SecurityMonitor::isRunnable(QStringLiteral("pdf")));
}

void MonitorsTest::dismissedFlagsStayHidden()
{
    const QList<ScannedFile> files{file(QStringLiteral("C:/u/Downloads"), QStringLiteral("setup.exe"))};
    const QList<SecurityFlag> first = SecurityMonitor::check(files);
    QCOMPARE(first.size(), 1);
    QVERIFY(SecurityMonitor::check(files, {first.first().key}).isEmpty());
}

void MonitorsTest::readsWindowsDownloadMark()
{
#ifdef Q_OS_WIN
    QTemporaryDir dir;
    const QString root = FileScanner::canonical(dir.path());
    const QString marked = fstest::write(root + QStringLiteral("/Tools/tool.exe"), "MZ");
    const QString plain = fstest::write(root + QStringLiteral("/Tools/other.exe"), "MZ");
    {
        QFile zone(QDir::toNativeSeparators(marked) + QStringLiteral(":Zone.Identifier"));
        if (!zone.open(QIODevice::WriteOnly)) {
            QSKIP("this file system has no alternate data streams");
        }
        zone.write("[ZoneTransfer]\r\nZoneId=3\r\n");
    }
    QVERIFY(SecurityMonitor::fromInternet(marked));
    QVERIFY(!SecurityMonitor::fromInternet(plain));
    const QList<SecurityFlag> flags = SecurityMonitor::check(FileScanner::scan({root}).files);
    QCOMPARE(flags.size(), 1);
    QCOMPARE(flags.first().name, QStringLiteral("tool.exe"));
    QCOMPARE(flags.first().reason, QStringLiteral("A program from the internet"));
#else
    QSKIP("Windows only");
#endif
}

void MonitorsTest::patternLearnerRecordsAMove()
{
    QTemporaryDir dir;
    const QString root = FileScanner::canonical(dir.path());
    QDir().mkpath(root + QStringLiteral("/Docs"));
    const QString moved = fstest::write(root + QStringLiteral("/Docs/a.pdf"), "a");
    Database db(QStringLiteral("m_learner"));
    QVERIFY(db.open(root + QStringLiteral("/m.sqlite")));
    const qint64 action = db.recordMove(QStringLiteral("Moved a.pdf"), root + QStringLiteral("/a.pdf"), moved);
    const qint64 id = PatternLearner::learnFromMove(&db, root + QStringLiteral("/a.pdf"), moved, action);
    QVERIFY(id > 0);
    QCOMPARE(db.pattern(id)->sourceFolder, root);
    QCOMPARE(db.pattern(id)->destinationFolder, root + QStringLiteral("/Docs"));
    QCOMPARE(db.pattern(id)->accepts, 1);
    QCOMPARE(db.action(action)->patternId, id);
    // No file type, no database, no record: nothing learned.
    QCOMPARE(PatternLearner::learnFromMove(&db, root + QStringLiteral("/README"), moved, action), qint64(-1));
    QCOMPARE(PatternLearner::learnFromMove(nullptr, root + QStringLiteral("/a.pdf"), moved, action), qint64(-1));
    QCOMPARE(PatternLearner::learnFromMove(&db, root + QStringLiteral("/a.pdf"), moved, -1), qint64(-1));
}

void MonitorsTest::backgroundServiceTicks()
{
    BackgroundService s;
    QVERIFY(!s.isRunning());
    QSignalSpy due(&s, &BackgroundService::due);
    s.start(10); // raised to the 1-second minimum
    QCOMPARE(s.intervalMs(), 1000);
    QVERIFY(due.wait(3000));
    s.stop();
    QVERIFY(!s.isRunning());
}

QTEST_GUILESS_MAIN(MonitorsTest)
#include "tst_monitors.moc"
