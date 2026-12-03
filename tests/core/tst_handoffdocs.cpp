// The Kiro handoff folder: the JSON data, the explanation documents, and the
// check that the documents mention everything the data can contain.
#include "core/Handoff.h"
#include "core/HandoffDocs.h"
#include "core/UiSettings.h"
#include "filesystem/FileScanner.h"
#include "intelligence/DecisionEngine.h"
#include "intelligence/PreferenceEngine.h"
#include "memory/Database.h"
#include "../filesystem/fs_test_helpers.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

using esheep::Database;
using esheep::Handoff;
using esheep::HandoffDocs;

namespace {
const QString kHome = QStringLiteral("C:/Users/sam");
const QDateTime kNow(QDate(2026, 3, 1), QTime(9, 30), QTimeZone::UTC);

QJsonObject parse(const QString &text)
{
    QJsonParseError e;
    const QJsonDocument d = QJsonDocument::fromJson(text.toUtf8(), &e);
    return e.error == QJsonParseError::NoError ? d.object() : QJsonObject();
}
} // namespace

class HandoffDocsTest : public QObject
{
    Q_OBJECT
private slots:
    void jsonCarriesTheSameFacts();
    void jsonRedactsAndShortens();
    void jsonWithoutADatabase();
    void guideNamesEveryJsonField();
    void glossaryNamesEveryValue();
    void numbersComeFromTheCode();
    void writesAllFiles();
    void failsCleanlyWhenTheFolderIsAFile();
};

void HandoffDocsTest::jsonCarriesTheSameFacts()
{
    QTemporaryDir dir;
    Database db(QStringLiteral("hd_facts"));
    QVERIFY(db.open(dir.filePath(QStringLiteral("h.sqlite"))));
    const qint64 id = db.recordPattern(QStringLiteral("pdf"), kHome + QStringLiteral("/Downloads"),
                                       kHome + QStringLiteral("/Documents"));
    QVERIFY(esheep::PreferenceEngine::recordOutcome(&db, id, true));
    QVERIFY(esheep::PreferenceEngine::recordOutcome(&db, id, false));
    QVERIFY(db.noteGap(QStringLiteral("no_rule"), QStringLiteral(".zip in ") + kHome + QStringLiteral("/Downloads")));
    const QVariantMap settings{{QStringLiteral("watched_folders"), QStringList{kHome + QStringLiteral("/Downloads")}},
                               {QStringLiteral("speech_bubbles"), true},
                               {QStringLiteral("chatter"), 2},
                               {QStringLiteral("sheep_name"), QStringLiteral("Dolly")}};

    const QString text = Handoff::buildJson(&db, esheep::PermissionLevel::Approve, settings, kHome, kNow);
    const QJsonObject o = parse(text);
    QVERIFY2(!o.isEmpty(), qPrintable(text));
    QCOMPARE(o.value(QStringLiteral("format_version")).toInt(), Handoff::jsonFormatVersion);
    QCOMPARE(o.value(QStringLiteral("generated_utc")).toString(), QStringLiteral("2026-03-01T09:30:00Z"));
    QCOMPARE(o.value(QStringLiteral("schema_version")).toInt(), Database::schemaVersion);
    QCOMPARE(o.value(QStringLiteral("permission_level")).toString(), QStringLiteral("approve"));
    QVERIFY(o.value(QStringLiteral("database_available")).toBool());
    QCOMPARE(o.value(QStringLiteral("watched_folders")).toArray().at(0).toString(), QStringLiteral("~/Downloads"));

    const QJsonArray patterns = o.value(QStringLiteral("patterns")).toArray();
    QCOMPARE(patterns.size(), 1);
    const QJsonObject p = patterns.at(0).toObject();
    QCOMPARE(p.value(QStringLiteral("id")).toInt(), static_cast<int>(id));
    QCOMPARE(p.value(QStringLiteral("file_type")).toString(), QStringLiteral("pdf"));
    QCOMPARE(p.value(QStringLiteral("source_folder")).toString(), QStringLiteral("~/Downloads"));
    QCOMPARE(p.value(QStringLiteral("destination_folder")).toString(), QStringLiteral("~/Documents"));
    QCOMPARE(p.value(QStringLiteral("score")).toDouble(), 0.5);
    QCOMPARE(p.value(QStringLiteral("accepts")).toInt(), 1);
    QCOMPARE(p.value(QStringLiteral("verdicts")).toInt(), 2);
    QCOMPARE(p.value(QStringLiteral("verdict")).toString(), QStringLiteral("observe"));
    QVERIFY(!p.value(QStringLiteral("automation_allowed")).toBool());

    const QJsonArray gaps = o.value(QStringLiteral("gaps")).toArray();
    QCOMPARE(gaps.size(), 1);
    QCOMPARE(gaps.at(0).toObject().value(QStringLiteral("kind")).toString(), QStringLiteral("no_rule"));
    QCOMPARE(gaps.at(0).toObject().value(QStringLiteral("detail")).toString(), QStringLiteral(".zip in ~/Downloads"));

    const QJsonArray corrections = o.value(QStringLiteral("corrections")).toArray();
    QCOMPARE(corrections.size(), 1);
    QCOMPARE(corrections.at(0).toObject().value(QStringLiteral("file_type")).toString(), QStringLiteral("pdf"));

    const QJsonObject s = o.value(QStringLiteral("settings")).toObject();
    QVERIFY(s.value(QStringLiteral("speech_bubbles")).isBool());
    QVERIFY(s.value(QStringLiteral("speech_bubbles")).toBool());
    QCOMPARE(s.value(QStringLiteral("chatter")).toInt(), 2);
    QCOMPARE(s.value(QStringLiteral("sheep_name")).toString(), QStringLiteral("Dolly"));
    QVERIFY(!s.contains(QStringLiteral("watched_folders"))); // listed at the top level
}

void HandoffDocsTest::jsonRedactsAndShortens()
{
    QTemporaryDir dir;
    const QString root = esheep::FileScanner::canonical(dir.path());
    const QByteArray secretContents = "TOP-SECRET-CONTENTS-4471";
    fstest::write(root + QStringLiteral("/Downloads/plan.pdf"), secretContents);
    Database db(QStringLiteral("hd_redact"));
    QVERIFY(db.open(root + QStringLiteral("/h.sqlite")));
    QVERIFY(db.recordPattern(QStringLiteral("pdf"), root + QStringLiteral("/Downloads"), root + QStringLiteral("/Documents")) > 0);
    QVERIFY(db.recordMove(QStringLiteral("Moved plan.pdf to Documents"), root + QStringLiteral("/Downloads/plan.pdf"),
                          root + QStringLiteral("/Documents/plan.pdf")) > 0);
    const QVariantMap settings{{QStringLiteral("watched_folders"), QStringList{root}},
                               {QStringLiteral("api_key"), QStringLiteral("sk-live-123456")},
                               {QStringLiteral("sync_token"), 12345}};
    const QString text = Handoff::buildJson(&db, esheep::PermissionLevel::Approve, settings, root);
    const QJsonObject s = parse(text).value(QStringLiteral("settings")).toObject();
    QCOMPARE(s.value(QStringLiteral("api_key")).toString(), QStringLiteral("(redacted)"));
    QCOMPARE(s.value(QStringLiteral("sync_token")).toString(), QStringLiteral("(redacted)"));
    QVERIFY(!text.contains(QStringLiteral("sk-live-123456")));
    QVERIFY(!text.contains(QString::fromLatin1(secretContents)));
    QVERIFY(!text.contains(QStringLiteral("plan.pdf")));
    QVERIFY(!text.contains(root));
}

void HandoffDocsTest::jsonWithoutADatabase()
{
    const QString text = Handoff::buildJson(nullptr, esheep::PermissionLevel::Observe, {}, kHome, kNow);
    const QJsonObject o = parse(text);
    QVERIFY2(!o.isEmpty(), qPrintable(text));
    QVERIFY(!o.value(QStringLiteral("database_available")).toBool());
    QCOMPARE(o.value(QStringLiteral("schema_version")).toInt(), -1);
    QVERIFY(o.value(QStringLiteral("patterns")).toArray().isEmpty());
    QVERIFY(o.value(QStringLiteral("gaps")).toArray().isEmpty());
    QVERIFY(o.value(QStringLiteral("corrections")).toArray().isEmpty());
}

// Every field the JSON can contain must be named in the guide, so a field added
// to the data without a line in the guide fails here.
void HandoffDocsTest::guideNamesEveryJsonField()
{
    QTemporaryDir dir;
    Database db(QStringLiteral("hd_fields"));
    QVERIFY(db.open(dir.filePath(QStringLiteral("h.sqlite"))));
    const qint64 id = db.recordPattern(QStringLiteral("pdf"), kHome + QStringLiteral("/Downloads"),
                                       kHome + QStringLiteral("/Documents"));
    QVERIFY(esheep::PreferenceEngine::recordOutcome(&db, id, false));
    QVERIFY(db.noteGap(QStringLiteral("no_rule"), QStringLiteral(".zip in x")));
    const QJsonObject o = parse(Handoff::buildJson(&db, esheep::PermissionLevel::Observe,
                                                   esheep::UiSettings::defaults(), kHome, kNow));
    const QString guide = HandoffDocs::guide();

    QStringList names = o.keys();
    for (const QString &arrayKey : {QStringLiteral("patterns"), QStringLiteral("gaps"), QStringLiteral("corrections")}) {
        const QJsonArray a = o.value(arrayKey).toArray();
        QVERIFY2(!a.isEmpty(), qPrintable(arrayKey));
        names << a.at(0).toObject().keys();
    }
    names.removeDuplicates();
    QVERIFY(names.size() > 20);
    for (const QString &n : std::as_const(names)) {
        QVERIFY2(guide.contains(QLatin1Char('`') + n + QLatin1Char('`')), qPrintable(QStringLiteral("GUIDE.md does not name `%1`").arg(n)));
    }
}

void HandoffDocsTest::glossaryNamesEveryValue()
{
    const QString glossary = HandoffDocs::glossary();
    // Every setting the app stores.
    for (const QString &k : esheep::UiSettings::keys()) {
        QVERIFY2(glossary.contains(QLatin1Char('`') + k + QLatin1Char('`')), qPrintable(QStringLiteral("setting `%1`").arg(k)));
    }
    // Every permission level and every pattern verdict.
    for (const QString &level : esheep::PermissionPolicy::levelNames()) {
        QVERIFY2(glossary.contains(QLatin1Char('`') + level + QLatin1Char('`')), qPrintable(level));
    }
    for (const char *v : {"observe", "ask", "act"}) {
        QVERIFY(glossary.contains(QLatin1Char('`') + QString::fromLatin1(v) + QLatin1Char('`')));
    }
    QCOMPARE(QString::fromLatin1(esheep::DecisionEngine::name(esheep::Verdict::Act)), QStringLiteral("act"));
    // Every gap kind the code writes (see FileWorker.cpp).
    for (const char *kind : {"no_rule", "blocked", "refused", "unreadable", "import_rejected"}) {
        QVERIFY2(glossary.contains(QLatin1Char('`') + QString::fromLatin1(kind) + QLatin1Char('`')), kind);
    }
}

void HandoffDocsTest::numbersComeFromTheCode()
{
    const QStringList all{HandoffDocs::guide(), HandoffDocs::glossary(), HandoffDocs::tasks()};
    const QRegularExpression marker(QStringLiteral("@[A-Z_]+@"));
    for (const QString &doc : all) {
        QVERIFY2(!marker.match(doc).hasMatch(), qPrintable(marker.match(doc).captured()));
    }
    const QString guide = HandoffDocs::guide();
    QVERIFY(guide.contains(QStringLiteral("score below 0.60")));
    QVERIFY(guide.contains(QStringLiteral("0.90 or more, and at least 10 verdicts")));
    QVERIFY(guide.contains(QStringLiteral("Format version %1").arg(Handoff::jsonFormatVersion)));
    QVERIFY(guide.contains(QStringLiteral("observe, suggest, approve, automate")));
    QVERIFY(HandoffDocs::tasks().contains(QStringLiteral("version %1").arg(Handoff::jsonFormatVersion)));
}

void HandoffDocsTest::writesAllFiles()
{
    QTemporaryDir dir;
    Database db(QStringLiteral("hd_write"));
    QVERIFY(db.open(dir.filePath(QStringLiteral("h.sqlite"))));
    QVERIFY(db.recordPattern(QStringLiteral("pdf"), kHome + QStringLiteral("/Downloads"), kHome + QStringLiteral("/Documents")) > 0);
    const QString out = dir.filePath(QStringLiteral("nested/handoff"));
    const QVariantMap settings = esheep::UiSettings::defaults();

    HandoffDocs::Result r = HandoffDocs::writeBundle(&db, esheep::PermissionLevel::Suggest, settings, out, kHome, kNow);
    QVERIFY2(r.ok, qPrintable(r.error));
    QCOMPARE(r.files.size(), 5);
    QCOMPARE(HandoffDocs::fileNames().size(), 5);
    for (const QString &name : HandoffDocs::fileNames()) {
        QFile f(QDir(out).filePath(name));
        QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(name));
        QVERIFY2(f.size() > 200, qPrintable(name));
    }
    {
        // Closed before the second run: Windows will not replace an open file.
        QFile json(QDir(out).filePath(QStringLiteral("kiro-handoff.json")));
        QVERIFY(json.open(QIODevice::ReadOnly));
        QVERIFY(!parse(QString::fromUtf8(json.readAll())).isEmpty());
        QFile md(QDir(out).filePath(QStringLiteral("kiro-handoff.md")));
        QVERIFY(md.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(md.readAll()).startsWith(QStringLiteral("# eSheep handoff for Kiro")));
    }

    // A second run replaces the files and leaves other files alone.
    fstest::write(out + QStringLiteral("/mine.txt"), "keep me");
    r = HandoffDocs::writeBundle(&db, esheep::PermissionLevel::Suggest, settings, out, kHome, kNow);
    QVERIFY2(r.ok, qPrintable(r.error));
    QVERIFY(QFileInfo::exists(out + QStringLiteral("/mine.txt")));
}

void HandoffDocsTest::failsCleanlyWhenTheFolderIsAFile()
{
    QTemporaryDir dir;
    fstest::write(dir.filePath(QStringLiteral("not-a-folder")), "x");
    const HandoffDocs::Result r = HandoffDocs::writeBundle(nullptr, esheep::PermissionLevel::Observe, {},
                                                           dir.filePath(QStringLiteral("not-a-folder")), kHome, kNow);
    QVERIFY(!r.ok);
    QVERIFY(!r.error.isEmpty());
    QVERIFY(r.files.isEmpty());
    const HandoffDocs::Result empty = HandoffDocs::writeBundle(nullptr, esheep::PermissionLevel::Observe, {}, QString());
    QVERIFY(!empty.ok);
}

QTEST_GUILESS_MAIN(HandoffDocsTest)
#include "tst_handoffdocs.moc"
