// FileScanner: only permitted folders, never through links.
#include "filesystem/FileScanner.h"
#include "fs_test_helpers.h"

#include <QSet>
#include <QTemporaryDir>
#include <QtTest>

using esheep::FileScanner;
using esheep::ScanOptions;

namespace {
QSet<QString> names(const esheep::ScanResult &r)
{
    QSet<QString> out;
    for (const auto &f : r.files) {
        out << f.fileName;
    }
    return out;
}
} // namespace

class FileScannerTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void listsFilesInPermittedFolders();
    void neverListsOutsideFiles();
    void skipsHiddenAndReviewFolders();
    void doesNotFollowJunctions();
    void doesNotFollowSymlinks();
    void skipsShortcuts();
    void isInsideRules();
    void watchedFolderValidation();
    void stopsAtMaxFiles();
    void overlappingFoldersCountOnce();

private:
    std::unique_ptr<QTemporaryDir> m_tmp;
    QString m_root;    // permitted
    QString m_outside; // not permitted
};

void FileScannerTest::init()
{
    if (m_tmp) {
        fstest::makeWritable(m_tmp->path());
    }
    m_tmp = std::make_unique<QTemporaryDir>();
    QVERIFY(m_tmp->isValid());
    m_root = FileScanner::canonical(m_tmp->path()) + QStringLiteral("/watched");
    m_outside = FileScanner::canonical(m_tmp->path()) + QStringLiteral("/private");
    QDir().mkpath(m_root);
    QDir().mkpath(m_outside);
    fstest::write(m_outside + QStringLiteral("/secret.txt"), "do not list me");
}

void FileScannerTest::listsFilesInPermittedFolders()
{
    fstest::write(m_root + QStringLiteral("/Report.PDF"), "12345");
    fstest::write(m_root + QStringLiteral("/sub/photo.jpg"), "abc");
    fstest::write(m_root + QStringLiteral("/README"), "x");
    const auto r = FileScanner::scan({m_root});
    QCOMPARE(names(r), (QSet<QString>{"Report.PDF", "photo.jpg", "README"}));
    for (const auto &f : r.files) {
        QVERIFY(FileScanner::isInside(f.path, {m_root}));
        if (f.fileName == QLatin1String("Report.PDF")) {
            QCOMPARE(f.fileType, QStringLiteral("pdf"));
            QCOMPARE(f.size, qint64(5));
            QCOMPARE(f.folder, m_root);
            QVERIFY(f.modified.isValid());
        }
        if (f.fileName == QLatin1String("README")) {
            QVERIFY(f.fileType.isEmpty());
        }
    }
    QVERIFY(!r.truncated);
}

void FileScannerTest::neverListsOutsideFiles()
{
    fstest::write(m_root + QStringLiteral("/a.txt"), "a");
    const auto r = FileScanner::scan({m_root});
    QVERIFY(!names(r).contains(QStringLiteral("secret.txt")));
    QVERIFY(FileScanner::scan({}).files.isEmpty()); // nothing permitted, nothing listed
}

void FileScannerTest::skipsHiddenAndReviewFolders()
{
    fstest::write(m_root + QStringLiteral("/shown.txt"), "a");
    const QString hidden = fstest::write(m_root + QStringLiteral("/hidden.txt"), "b");
    fstest::makeHidden(hidden);
    fstest::write(m_root + QStringLiteral("/.cache/x.txt"), "c"); // dot-folder
    fstest::makeHidden(m_root + QStringLiteral("/.cache"));
    fstest::write(m_root + QStringLiteral("/eSheep Review/copy.txt"), "d");
    const auto r = FileScanner::scan({m_root});
    QCOMPARE(names(r), QSet<QString>{QStringLiteral("shown.txt")});
}

void FileScannerTest::doesNotFollowJunctions()
{
    fstest::write(m_root + QStringLiteral("/own.txt"), "a");
    const QString link = m_root + QStringLiteral("/to-private");
    QVERIFY2(fstest::makeJunction(link, m_outside), "could not create a junction");
    const auto r = FileScanner::scan({m_root});
    QCOMPARE(names(r), QSet<QString>{QStringLiteral("own.txt")});
    QVERIFY(r.skipped.join(QLatin1Char('\n')).contains(QStringLiteral("to-private")));
    // A path through the junction resolves outside, so it is not "inside".
    QVERIFY(!FileScanner::isInside(link + QStringLiteral("/secret.txt"), {m_root}));
    // And a junction cannot be watched.
    QString why;
    QVERIFY(!FileScanner::validateWatchedFolder(link, nullptr, &why));
}

void FileScannerTest::doesNotFollowSymlinks()
{
    const QString fileLink = m_root + QStringLiteral("/secret-link.txt");
    const QString dirLink = m_root + QStringLiteral("/private-link");
    const bool madeFile = fstest::makeSymlink(fileLink, m_outside + QStringLiteral("/secret.txt"), false);
    const bool madeDir = fstest::makeSymlink(dirLink, m_outside, true);
    if (!madeFile || !madeDir) {
        QSKIP("Windows refused to create symbolic links (needs Developer Mode or admin rights); "
              "junctions and shortcuts are tested separately.");
    }
    const auto r = FileScanner::scan({m_root});
    const bool insideThroughLink = FileScanner::isInside(dirLink + QStringLiteral("/secret.txt"), {m_root});
    // Remove the links themselves (not their targets) so the temporary folder
    // can be cleaned up: a directory link has to be removed as a folder.
    QVERIFY(QFile::remove(fileLink));
    QVERIFY(QDir().rmdir(dirLink));
    QVERIFY(QFileInfo::exists(m_outside + QStringLiteral("/secret.txt"))); // the target is untouched
    QVERIFY(r.files.isEmpty());
    QCOMPARE(r.skipped.size(), 2);
    QVERIFY(!insideThroughLink);
}

void FileScannerTest::skipsShortcuts()
{
    const QString target = fstest::write(m_root + QStringLiteral("/real.txt"), "a");
    const QString shortcut = m_root + QStringLiteral("/real.txt.lnk");
    QVERIFY(QFile::link(target, shortcut)); // a .lnk shortcut on Windows
    const auto r = FileScanner::scan({m_root});
    QCOMPARE(names(r), QSet<QString>{QStringLiteral("real.txt")});
}

void FileScannerTest::isInsideRules()
{
    const QString file = fstest::write(m_root + QStringLiteral("/a/b.txt"), "x");
    QVERIFY(FileScanner::isInside(file, {m_root}));
    QVERIFY(FileScanner::isInside(m_root, {m_root}));
    QVERIFY(FileScanner::isInside(m_root + QStringLiteral("/not/made/yet"), {m_root}));
    QVERIFY(!FileScanner::isInside(m_outside + QStringLiteral("/secret.txt"), {m_root}));
    QVERIFY(!FileScanner::isInside(m_root + QStringLiteral("/../private/secret.txt"), {m_root}));
    // A sibling whose name starts the same is not inside.
    QDir().mkpath(m_root + QStringLiteral("ish"));
    QVERIFY(!FileScanner::isInside(m_root + QStringLiteral("ish/x.txt"), {m_root}));
    QVERIFY(!FileScanner::isInside(QString(), {m_root}));
    QVERIFY(!FileScanner::isInside(file, {}));
#ifdef Q_OS_WIN
    QVERIFY(FileScanner::isInside(file.toUpper(), {m_root})); // Windows paths ignore case
#endif
}

void FileScannerTest::watchedFolderValidation()
{
    QString normalized, why;
    QVERIFY(FileScanner::validateWatchedFolder(m_root, &normalized, &why));
    QCOMPARE(normalized, m_root);
    QVERIFY(!FileScanner::validateWatchedFolder(m_root + QStringLiteral("/missing"), nullptr, &why));
    QVERIFY(!why.isEmpty());
    const QString file = fstest::write(m_root + QStringLiteral("/f.txt"), "x");
    QVERIFY(!FileScanner::validateWatchedFolder(file, nullptr, &why));
    QVERIFY(!FileScanner::validateWatchedFolder(QDir::rootPath(), nullptr, &why));
#ifdef Q_OS_WIN
    QVERIFY(!FileScanner::validateWatchedFolder(qEnvironmentVariable("SystemRoot"), nullptr, &why));
    QVERIFY(!FileScanner::validateWatchedFolder(qEnvironmentVariable("ProgramFiles"), nullptr, &why));
#endif
}

void FileScannerTest::stopsAtMaxFiles()
{
    for (int i = 0; i < 12; ++i) {
        fstest::write(m_root + QStringLiteral("/f%1.txt").arg(i), "x");
    }
    ScanOptions o;
    o.maxFiles = 5;
    const auto r = FileScanner::scan({m_root}, o);
    QCOMPARE(r.files.size(), 5);
    QVERIFY(r.truncated);
}

void FileScannerTest::overlappingFoldersCountOnce()
{
    fstest::write(m_root + QStringLiteral("/sub/x.txt"), "x");
    const auto r = FileScanner::scan({m_root, m_root + QStringLiteral("/sub")});
    QCOMPARE(r.files.size(), 1);
}

QTEST_GUILESS_MAIN(FileScannerTest)
#include "tst_filescanner.moc"
