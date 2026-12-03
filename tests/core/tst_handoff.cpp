// The Markdown handoff for Kiro: built from records only, with secrets
// redacted, the home folder shortened, and no file contents.
#include "core/Handoff.h"
#include "filesystem/FileScanner.h"
#include "intelligence/PreferenceEngine.h"
#include "memory/Database.h"
#include "../filesystem/fs_test_helpers.h"

#include <QTemporaryDir>
#include <QtTest>

using esheep::Database;
using esheep::Handoff;

class HandoffTest : public QObject
{
    Q_OBJECT

private slots:
    void listsWhatWasLearned();
    void redactsSecrets();
    void neverIncludesFileContents();
    void shortensTheHomeFolder();
    void worksWithoutADatabase();
};

void HandoffTest::listsWhatWasLearned()
{
    QTemporaryDir dir;
    Database db(QStringLiteral("h_learned"));
    QVERIFY(db.open(dir.filePath(QStringLiteral("h.sqlite"))));
    const QString home = QStringLiteral("C:/Users/sam");
    const qint64 id = db.recordPattern(QStringLiteral("pdf"), home + QStringLiteral("/Downloads"),
                                       home + QStringLiteral("/Documents"));
    QVERIFY(esheep::PreferenceEngine::recordOutcome(&db, id, true));
    QVERIFY(esheep::PreferenceEngine::recordOutcome(&db, id, false));
    QVERIFY(db.noteGap(QStringLiteral("no_rule"), QStringLiteral(".zip in ") + home + QStringLiteral("/Downloads")));
    const QVariantMap settings{{QStringLiteral("watched_folders"), QStringList{home + QStringLiteral("/Downloads")}},
                               {QStringLiteral("speech_bubbles"), true}};

    const QString md = Handoff::build(&db, esheep::PermissionLevel::Approve, settings, home,
                                      QDateTime(QDate(2026, 3, 1), QTime(9, 30), QTimeZone::UTC));
    QVERIFY(md.startsWith(QStringLiteral("# eSheep handoff for Kiro")));
    QVERIFY(md.contains(QStringLiteral("Written 2026-03-01 09:30 UTC")));
    QVERIFY(md.contains(QStringLiteral("- Schema version: 3")));
    QVERIFY(md.contains(QStringLiteral("- Permission level: approve")));
    QVERIFY(md.contains(QStringLiteral("- ~/Downloads")));
    QVERIFY2(md.contains(QStringLiteral(".pdf from ~/Downloads to ~/Documents: score 0.50 (1 of 2 accepted)")), qPrintable(md));
    QVERIFY(md.contains(QStringLiteral("verdict observe")));
    QVERIFY(md.contains(QStringLiteral("- no_rule: .zip in ~/Downloads (1 times")));
    QVERIFY(md.contains(QStringLiteral(".pdf from ~/Downloads to ~/Documents was not right")));
    QVERIFY(md.contains(QStringLiteral("- speech_bubbles: on")));
    QVERIFY(!md.contains(home)); // the home folder is always "~"
}

void HandoffTest::redactsSecrets()
{
    QVERIFY(Handoff::looksSecret(QStringLiteral("api_key")));
    QVERIFY(Handoff::looksSecret(QStringLiteral("GitHubToken")));
    QVERIFY(Handoff::looksSecret(QStringLiteral("client_secret")));
    QVERIFY(Handoff::looksSecret(QStringLiteral("password")));
    QVERIFY(!Handoff::looksSecret(QStringLiteral("speech_bubbles")));

    const QVariantMap settings{{QStringLiteral("api_key"), QStringLiteral("sk-live-123456")},
                               {QStringLiteral("sync_token"), QStringLiteral("tok_abcdef")},
                               {QStringLiteral("smtp_password"), QStringLiteral("hunter2")},
                               {QStringLiteral("sheep_name"), QStringLiteral("Dolly")}};
    const QString md = Handoff::build(nullptr, esheep::PermissionLevel::Observe, settings, QStringLiteral("C:/Users/sam"));
    QVERIFY(!md.contains(QStringLiteral("sk-live-123456")));
    QVERIFY(!md.contains(QStringLiteral("tok_abcdef")));
    QVERIFY(!md.contains(QStringLiteral("hunter2")));
    QVERIFY(md.contains(QStringLiteral("- api_key: (redacted)")));
    QVERIFY(md.contains(QStringLiteral("- sheep_name: Dolly")));
}

void HandoffTest::neverIncludesFileContents()
{
    QTemporaryDir dir;
    const QString root = esheep::FileScanner::canonical(dir.path());
    const QByteArray secret = "TOP-SECRET-CONTENTS-4471";
    fstest::write(root + QStringLiteral("/Downloads/plan.pdf"), secret);
    Database db(QStringLiteral("h_contents"));
    QVERIFY(db.open(root + QStringLiteral("/h.sqlite")));
    QVERIFY(db.recordPattern(QStringLiteral("pdf"), root + QStringLiteral("/Downloads"), root + QStringLiteral("/Documents")) > 0);
    QVERIFY(db.recordMove(QStringLiteral("Moved plan.pdf to Documents"), root + QStringLiteral("/Downloads/plan.pdf"),
                          root + QStringLiteral("/Documents/plan.pdf")) > 0);
    const QVariantMap settings{{QStringLiteral("watched_folders"), QStringList{root}}};
    const QString md = Handoff::build(&db, esheep::PermissionLevel::Approve, settings, root);
    QVERIFY(!md.contains(QString::fromLatin1(secret)));
    QVERIFY(!md.contains(QStringLiteral("plan.pdf"))); // not even file names from the history
}

void HandoffTest::shortensTheHomeFolder()
{
    QCOMPARE(Handoff::tidyPath(QStringLiteral("C:/Users/sam"), QStringLiteral("C:/Users/sam")), QStringLiteral("~"));
    QCOMPARE(Handoff::tidyPath(QStringLiteral("C:\\Users\\sam\\Downloads"), QStringLiteral("C:/Users/sam")),
             QStringLiteral("~/Downloads"));
    QCOMPARE(Handoff::tidyPath(QStringLiteral("C:/Users/samantha/x"), QStringLiteral("C:/Users/sam")),
             QStringLiteral("C:/Users/samantha/x")); // only the whole folder name
    QCOMPARE(Handoff::tidyPath(QStringLiteral(".pdf in C:/Users/sam/Downloads"), QStringLiteral("C:/Users/sam")),
             QStringLiteral(".pdf in ~/Downloads"));
}

void HandoffTest::worksWithoutADatabase()
{
    const QString md = Handoff::build(nullptr, esheep::PermissionLevel::Observe, {}, QStringLiteral("C:/Users/sam"));
    QVERIFY(md.contains(QStringLiteral("- Database: not available")));
    QVERIFY(md.contains(QStringLiteral("## Learned patterns")));
    QVERIFY(md.contains(QStringLiteral("(none)")));
}

QTEST_GUILESS_MAIN(HandoffTest)
#include "tst_handoff.moc"
