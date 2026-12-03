// DuplicateDetector: same size, then same SHA-256; locked files reported.
#include "filesystem/DuplicateDetector.h"
#include "filesystem/FileScanner.h"
#include "fs_test_helpers.h"

#include <QCryptographicHash>
#include <QTemporaryDir>
#include <QtTest>

using esheep::DuplicateDetector;
using esheep::FileScanner;

class DuplicateDetectorTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void findsIdenticalFilesAndKeepsTheOldest();
    void sameSizeDifferentContentIsNotADuplicate();
    void emptyFilesAreIgnored();
    void lockedFilesAreReportedNotGuessed();
    void hashCoversTheWholeFile();
    void readsNothingWhenNoSizesMatch();

private:
    std::unique_ptr<QTemporaryDir> m_tmp;
    QString m_root;
};

void DuplicateDetectorTest::init()
{
    if (m_tmp) {
        fstest::makeWritable(m_tmp->path());
    }
    m_tmp = std::make_unique<QTemporaryDir>();
    QVERIFY(m_tmp->isValid());
    m_root = FileScanner::canonical(m_tmp->path());
}

void DuplicateDetectorTest::findsIdenticalFilesAndKeepsTheOldest()
{
    const QByteArray same = "the same bytes in every copy";
    const QString a = fstest::write(m_root + QStringLiteral("/a.txt"), same);
    const QString b = fstest::write(m_root + QStringLiteral("/sub/b.txt"), same);
    const QString c = fstest::write(m_root + QStringLiteral("/c copy.txt"), same);
    fstest::write(m_root + QStringLiteral("/other.txt"), QByteArray(same.size(), 'z')); // same size, different
    fstest::write(m_root + QStringLiteral("/unique.txt"), "short");
    // Make b the oldest.
    QFile fb(b);
    QVERIFY(fb.open(QIODevice::ReadWrite));
    QVERIFY(fb.setFileTime(QDateTime::currentDateTimeUtc().addDays(-30), QFileDevice::FileModificationTime));
    fb.close();

    QStringList errors;
    const auto groups = DuplicateDetector::find(FileScanner::scan({m_root}).files, &errors);
    QVERIFY(errors.isEmpty());
    QCOMPARE(groups.size(), 1);
    QCOMPARE(groups.first().size, qint64(same.size()));
    QCOMPARE(groups.first().files.size(), 3);
    QCOMPARE(groups.first().files.first().path, b); // oldest kept
    QStringList extras{groups.first().files[1].path, groups.first().files[2].path};
    extras.sort();
    QStringList expected{a, c};
    expected.sort();
    QCOMPARE(extras, expected);
}

void DuplicateDetectorTest::sameSizeDifferentContentIsNotADuplicate()
{
    fstest::write(m_root + QStringLiteral("/x.bin"), "AAAA");
    fstest::write(m_root + QStringLiteral("/y.bin"), "AAAB");
    QVERIFY(DuplicateDetector::find(FileScanner::scan({m_root}).files).isEmpty());
}

void DuplicateDetectorTest::emptyFilesAreIgnored()
{
    fstest::write(m_root + QStringLiteral("/e1.txt"), "");
    fstest::write(m_root + QStringLiteral("/e2.txt"), "");
    QVERIFY(DuplicateDetector::find(FileScanner::scan({m_root}).files).isEmpty());
}

void DuplicateDetectorTest::lockedFilesAreReportedNotGuessed()
{
    const QByteArray same = "locked or not";
    fstest::write(m_root + QStringLiteral("/1.txt"), same);
    fstest::write(m_root + QStringLiteral("/2.txt"), same);
    const QString locked = fstest::write(m_root + QStringLiteral("/3.txt"), same);
    const auto files = FileScanner::scan({m_root}).files;
    fstest::Lock lock(locked);
    QVERIFY2(lock.held(), "could not lock the test file");
    QStringList errors;
    const auto groups = DuplicateDetector::find(files, &errors);
    QCOMPARE(errors.size(), 1);
    QVERIFY(errors.first().contains(QStringLiteral("3.txt")));
    QCOMPARE(groups.size(), 1);
    QCOMPARE(groups.first().files.size(), 2); // the locked copy is left out
}

void DuplicateDetectorTest::hashCoversTheWholeFile()
{
    // Bigger than several chunks, differing only in the last byte.
    QByteArray big(int(DuplicateDetector::chunkSize * 3 + 17), 'q');
    const QString p1 = fstest::write(m_root + QStringLiteral("/big1.bin"), big);
    big[big.size() - 1] = 'r';
    const QString p2 = fstest::write(m_root + QStringLiteral("/big2.bin"), big);
    QCOMPARE(DuplicateDetector::hashFile(p2), QCryptographicHash::hash(big, QCryptographicHash::Sha256));
    QVERIFY(DuplicateDetector::hashFile(p1) != DuplicateDetector::hashFile(p2));
    QVERIFY(DuplicateDetector::find(FileScanner::scan({m_root}).files).isEmpty());
    QString error;
    QVERIFY(DuplicateDetector::hashFile(m_root + QStringLiteral("/missing.bin"), &error).isEmpty());
    QVERIFY(!error.isEmpty());
}

void DuplicateDetectorTest::readsNothingWhenNoSizesMatch()
{
    // A file that cannot be opened is never touched when its size is unique.
    const QString lonely = fstest::write(m_root + QStringLiteral("/lonely.txt"), "only one this size");
    fstest::write(m_root + QStringLiteral("/other.txt"), "x");
    const auto files = FileScanner::scan({m_root}).files;
    fstest::Lock lock(lonely);
    QStringList errors;
    QVERIFY(DuplicateDetector::find(files, &errors).isEmpty());
    QVERIFY(errors.isEmpty());
}

QTEST_GUILESS_MAIN(DuplicateDetectorTest)
#include "tst_duplicatedetector.moc"
