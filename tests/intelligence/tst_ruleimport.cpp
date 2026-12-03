// JSON sorting-rule import: strict validation, practice in an empty folder,
// a preview that moves nothing, and patterns only after approval. Imported
// files are data; nothing in them is ever run.
#include "intelligence/DecisionEngine.h"
#include "intelligence/PreferenceEngine.h"
#include "intelligence/RuleImport.h"
#include "filesystem/FileScanner.h"
#include "memory/Database.h"
#include "../filesystem/fs_test_helpers.h"

#include <QDir>
#include <QTemporaryDir>
#include <QtTest>

using esheep::Database;
using esheep::FileScanner;
using esheep::ImportCheck;
using esheep::RuleImport;

namespace {

QByteArray oneRule(const QByteArray &ruleBody)
{
    return QByteArray(R"({"version": 1, "rules": [)") + ruleBody + "]}";
}

QByteArray pdfRule(const QByteArray &source, const QByteArray &destination)
{
    return oneRule(R"({"name": "PDFs", "extensions": ["pdf"], "source": ")" + source + R"(", "destination": ")"
                   + destination + R"("})");
}

bool anyErrorContains(const ImportCheck &c, const QString &needle)
{
    for (const QString &e : c.errors) {
        if (e.contains(needle, Qt::CaseInsensitive)) {
            return true;
        }
    }
    return false;
}

} // namespace

class RuleImportTest : public QObject
{
    Q_OBJECT

private slots:
    void acceptsAValidFile();
    void rejectsUnknownKeys();
    void neverRunsAnything();
    void rejectsBadVersionsAndShapes();
    void rejectsUnsafePaths_data();
    void rejectsUnsafePaths();
    void rejectsBadExtensions();
    void enforcesLimits();
    void parseFileChecksTheFile();
    void practiceUsesOnlyThePracticeFolder();
    void practiceNeedsAnEmptyFolder();
    void previewMovesNothing();
    void applyStartsAtAsk();

private:
    QTemporaryDir m_dir;
    int m_n = 0;
    QString fresh(const QString &name)
    {
        const QString p = m_dir.filePath(QStringLiteral("%1-%2").arg(name).arg(++m_n));
        QDir().mkpath(p);
        return FileScanner::canonical(p);
    }
};

void RuleImportTest::acceptsAValidFile()
{
    const ImportCheck c = RuleImport::parse(R"({
        "version": 1,
        "description": "My rules",
        "rules": [
            {"name": "PDFs to Documents", "extensions": ["pdf", ".PDF"], "source": "Downloads", "destination": "Documents"},
            {"name": "Loose pictures", "extensions": ["jpg", "png"], "source": ".", "destination": "Pictures/Sorted"}
        ]})");
    QVERIFY2(c.ok, qPrintable(c.errors.join(QLatin1Char('\n'))));
    QCOMPARE(c.rules.size(), 2);
    QCOMPARE(c.rules[0].extensions, QStringList{QStringLiteral("pdf")}); // dot dropped, lower case, deduplicated
    QCOMPARE(c.rules[1].source, QStringLiteral("."));
    QCOMPARE(c.rules[1].destination, QStringLiteral("Pictures/Sorted"));
    // Round trip through the map form used between threads.
    QCOMPARE(esheep::ImportedRule::fromMap(c.rules[1].toMap()).extensions, c.rules[1].extensions);
}

void RuleImportTest::rejectsUnknownKeys()
{
    const ImportCheck top = RuleImport::parse(R"({"version": 1, "script": "x", "rules": [
        {"name": "a", "extensions": ["pdf"], "source": ".", "destination": "b"}]})");
    QVERIFY(!top.ok);
    QVERIFY(anyErrorContains(top, QStringLiteral("script")));

    const ImportCheck rule = RuleImport::parse(oneRule(
        R"({"name": "a", "extensions": ["pdf"], "source": ".", "destination": "b", "exec": "rm -rf /"})"));
    QVERIFY(!rule.ok);
    QVERIFY(anyErrorContains(rule, QStringLiteral("exec")));
    QVERIFY(rule.rules.isEmpty());
}

void RuleImportTest::neverRunsAnything()
{
    // A file that tries to run commands through extra keys and through values.
    const QString marker = m_dir.filePath(QStringLiteral("ran.txt"));
    const QByteArray cmd = QDir::toNativeSeparators(marker).toUtf8().replace('\\', "\\\\");
    const ImportCheck c = RuleImport::parse(
        QByteArray(R"({"version": 1, "onLoad": "cmd /c echo x > )") + cmd + R"j(", "rules": [
            {"name": "$(echo x > ran.txt)", "extensions": ["pdf"], "source": ".", "destination": "Docs"},
            {"name": "b", "extensions": ["`calc`"], "source": ".", "destination": "Docs"}]})j");
    QVERIFY(!c.ok);
    QVERIFY(anyErrorContains(c, QStringLiteral("onLoad")));
    QVERIFY(anyErrorContains(c, QStringLiteral("extension")));
    // A command-like name is kept as plain text, never run.
    QCOMPARE(c.rules.size(), 1);
    QVERIFY(c.rules.first().name.startsWith(QStringLiteral("$(echo")));
    QVERIFY(!QFileInfo::exists(marker));
}

void RuleImportTest::rejectsBadVersionsAndShapes()
{
    QVERIFY(!RuleImport::parse("not json").ok);
    QVERIFY(!RuleImport::parse("[1, 2]").ok);
    QVERIFY(!RuleImport::parse(R"({"version": 2, "rules": [{"name": "a", "extensions": ["pdf"], "source": ".", "destination": "b"}]})").ok);
    QVERIFY(!RuleImport::parse(R"({"version": "1", "rules": [{"name": "a", "extensions": ["pdf"], "source": ".", "destination": "b"}]})").ok);
    QVERIFY(!RuleImport::parse(R"({"version": 1, "rules": []})").ok);
    QVERIFY(!RuleImport::parse(R"({"version": 1, "rules": {"a": 1}})").ok);
    QVERIFY(!RuleImport::parse(R"({"version": 1, "rules": ["pdf"]})").ok);
    QVERIFY(!RuleImport::parse(oneRule(R"({"name": "", "extensions": ["pdf"], "source": ".", "destination": "b"})")).ok);
    QVERIFY(!RuleImport::parse(oneRule(R"({"extensions": ["pdf"], "source": ".", "destination": "b"})")).ok);
    QVERIFY(!RuleImport::parse(oneRule(R"({"name": "a", "extensions": ["pdf"], "source": 3, "destination": "b"})")).ok);
    QVERIFY(!RuleImport::parse(oneRule(R"({"name": "a", "extensions": ["pdf"], "source": "b", "destination": "b"})")).ok);
    const QByteArray longDescription = "\"" + QByteArray(201, 'x') + "\"";
    QVERIFY(!RuleImport::parse(R"({"version": 1, "description": )" + longDescription
                               + R"(, "rules": [{"name": "a", "extensions": ["pdf"], "source": ".", "destination": "b"}]})")
                 .ok);
}

void RuleImportTest::rejectsUnsafePaths_data()
{
    QTest::addColumn<QByteArray>("source");
    QTest::addColumn<QByteArray>("destination");
    QTest::newRow("parent") << QByteArray(".") << QByteArray("..");
    QTest::newRow("parent inside") << QByteArray(".") << QByteArray("Docs/../../Windows");
    QTest::newRow("absolute") << QByteArray(".") << QByteArray("/etc");
    QTest::newRow("drive") << QByteArray(".") << QByteArray("C:/Windows");
    QTest::newRow("drive backslash") << QByteArray("C:\\\\Users") << QByteArray("Docs");
    QTest::newRow("unc") << QByteArray(".") << QByteArray("\\\\\\\\server\\\\share");
    QTest::newRow("dot destination") << QByteArray("Downloads") << QByteArray(".");
    QTest::newRow("review folder") << QByteArray(".") << QByteArray("eSheep Review");
    QTest::newRow("review folder inside") << QByteArray(".") << QByteArray("a/esheep review/b");
    QTest::newRow("bad characters") << QByteArray(".") << QByteArray("a|b");
    QTest::newRow("empty") << QByteArray("") << QByteArray("Docs");
    QTest::newRow("trailing dot") << QByteArray(".") << QByteArray("Docs.");
}

void RuleImportTest::rejectsUnsafePaths()
{
    QFETCH(QByteArray, source);
    QFETCH(QByteArray, destination);
    const ImportCheck c = RuleImport::parse(pdfRule(source, destination));
    QVERIFY(!c.ok);
    QVERIFY(c.rules.isEmpty());
}

void RuleImportTest::rejectsBadExtensions()
{
    for (const QByteArray &ext : {QByteArray("\"p.df\""), QByteArray("\"\""), QByteArray("\"exe;rm\""),
                                  QByteArray("\"abcdefghijk\""), QByteArray("7")}) {
        const ImportCheck c = RuleImport::parse(
            oneRule(R"({"name": "a", "extensions": [)" + ext + R"(], "source": ".", "destination": "b"})"));
        QVERIFY2(!c.ok, ext.constData());
    }
    QByteArray many = "[";
    for (int i = 0; i < 21; ++i) {
        many += (i ? ",\"e" : "\"e") + QByteArray::number(i) + "\"";
    }
    many += "]";
    QVERIFY(!RuleImport::parse(oneRule(R"({"name": "a", "extensions": )" + many + R"(, "source": ".", "destination": "b"})")).ok);
}

void RuleImportTest::enforcesLimits()
{
    QByteArray rules;
    for (int i = 0; i <= RuleImport::maxRules; ++i) {
        rules += (i ? "," : "") + QByteArray(R"({"name": "r", "extensions": ["pdf"], "source": ".", "destination": "b"})");
    }
    const ImportCheck tooMany = RuleImport::parse(R"({"version": 1, "rules": [)" + rules + "]}");
    QVERIFY(!tooMany.ok);
    QVERIFY(anyErrorContains(tooMany, QStringLiteral("limit")));

    QByteArray big = pdfRule(".", "Docs");
    big.insert(1, QByteArray(" ").repeated(RuleImport::maxBytes));
    QVERIFY(!RuleImport::parse(big).ok);
}

void RuleImportTest::parseFileChecksTheFile()
{
    const QString folder = fresh(QStringLiteral("files"));
    QVERIFY(!RuleImport::parseFile(folder + QStringLiteral("/missing.json")).ok);
    QVERIFY(!RuleImport::parseFile(folder).ok); // a folder, not a file
    const QString good = fstest::write(folder + QStringLiteral("/good.json"), pdfRule(".", "Docs"));
    QVERIFY(RuleImport::parseFile(good).ok);
    const QString big = fstest::write(folder + QStringLiteral("/big.json"), QByteArray(RuleImport::maxBytes + 10, ' '));
    const ImportCheck c = RuleImport::parseFile(big);
    QVERIFY(!c.ok);
    QVERIFY(anyErrorContains(c, QStringLiteral("KB")));
}

void RuleImportTest::practiceUsesOnlyThePracticeFolder()
{
    // A "user" folder with files the rules would match: it must not change.
    const QString user = fresh(QStringLiteral("user"));
    fstest::write(user + QStringLiteral("/Downloads/real.pdf"), "real");
    fstest::write(user + QStringLiteral("/photo.jpg"), "real");
    const int userFiles = fstest::countFiles(user);

    const ImportCheck c = RuleImport::parse(R"({"version": 1, "rules": [
        {"name": "PDFs", "extensions": ["pdf"], "source": "Downloads", "destination": "Documents"},
        {"name": "Photos", "extensions": ["jpg", "png"], "source": ".", "destination": "Pictures/2026"}]})");
    QVERIFY(c.ok);
    const QString practice = fresh(QStringLiteral("practice"));
    const esheep::PracticeResult r = RuleImport::practise(c.rules, practice);
    QVERIFY2(r.ok, qPrintable(r.failures.join(QLatin1Char('\n'))));
    QCOMPARE(r.tried, 3);
    QVERIFY(QFileInfo::exists(practice + QStringLiteral("/play/Documents/practice sample.pdf")));
    QVERIFY(QFileInfo::exists(practice + QStringLiteral("/play/Pictures/2026/practice sample.png")));
    QVERIFY(!QFileInfo::exists(practice + QStringLiteral("/play/Downloads/practice sample.pdf")));

    QCOMPARE(fstest::countFiles(user), userFiles);
    QVERIFY(QFileInfo::exists(user + QStringLiteral("/Downloads/real.pdf")));
    QVERIFY(QFileInfo::exists(user + QStringLiteral("/photo.jpg")));
}

void RuleImportTest::practiceNeedsAnEmptyFolder()
{
    const ImportCheck c = RuleImport::parse(pdfRule(".", "Docs"));
    QVERIFY(c.ok);
    const QString used = fresh(QStringLiteral("used"));
    const QString keep = fstest::write(used + QStringLiteral("/mine.pdf"), "mine");
    const esheep::PracticeResult r = RuleImport::practise(c.rules, used);
    QVERIFY(!r.ok);
    QCOMPARE(r.tried, 0);
    QVERIFY(QFileInfo::exists(keep));
    QCOMPARE(fstest::countFiles(used), 1);
    QVERIFY(!RuleImport::practise(c.rules, m_dir.filePath(QStringLiteral("nope"))).ok);
}

void RuleImportTest::previewMovesNothing()
{
    const QString root = fresh(QStringLiteral("preview"));
    fstest::write(root + QStringLiteral("/a.pdf"), "a");
    fstest::write(root + QStringLiteral("/b.PDF"), "b");
    fstest::write(root + QStringLiteral("/c.txt"), "c");
    fstest::write(root + QStringLiteral("/Docs/d.pdf"), "d");
    const ImportCheck c = RuleImport::parse(pdfRule(".", "Docs"));
    QVERIFY(c.ok);
    const QList<esheep::ScannedFile> files = FileScanner::scan({root}).files;
    QCOMPARE(RuleImport::preview(c.rules, {root}, files), 2); // a.pdf and b.PDF, not Docs/d.pdf
    QCOMPARE(fstest::countFiles(root), 4);
    QVERIFY(QFileInfo::exists(root + QStringLiteral("/a.pdf")));
}

void RuleImportTest::applyStartsAtAsk()
{
    const QString one = fresh(QStringLiteral("watchA"));
    const QString two = fresh(QStringLiteral("watchB"));
    const ImportCheck c = RuleImport::parse(R"({"version": 1, "rules": [
        {"name": "Docs", "extensions": ["pdf", "docx"], "source": ".", "destination": "Documents"}]})");
    QVERIFY(c.ok);
    QCOMPARE(RuleImport::apply(nullptr, c.rules, {one}), -1);

    Database db(QStringLiteral("ri_apply"));
    QVERIFY(db.open(m_dir.filePath(QStringLiteral("apply.sqlite"))));
    QVERIFY(db.patterns().isEmpty()); // nothing until apply (approval)
    QCOMPARE(RuleImport::apply(&db, c.rules, {one, two}), 4);
    const QList<esheep::FilePattern> patterns = db.patterns();
    QCOMPARE(patterns.size(), 4);
    for (const esheep::FilePattern &p : patterns) {
        QCOMPARE(p.accepts, 1);
        QCOMPARE(p.total, 1);
        QCOMPARE(p.confidence, 2.0 / 3.0);
        QVERIFY(p.destinationFolder.endsWith(QStringLiteral("/Documents")));
        QCOMPARE(esheep::DecisionEngine::decide(esheep::PreferenceEngine::score(p.accepts, p.total), p.total,
                                                esheep::PermissionLevel::Automate, true),
                 esheep::Verdict::Ask);
    }
    QVERIFY(QDir(one).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).isEmpty()); // apply moves nothing
}

QTEST_GUILESS_MAIN(RuleImportTest)
#include "tst_ruleimport.moc"
