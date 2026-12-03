// Phase 5 learning: the PreferenceEngine score, the DecisionEngine thresholds,
// corrections, the gap log and keyword search.
#include "intelligence/DecisionEngine.h"
#include "intelligence/PatternLearner.h"
#include "intelligence/PreferenceEngine.h"
#include "memory/Database.h"

#include <QTemporaryDir>
#include <QtTest>

#include <limits>

using esheep::Database;
using esheep::DecisionEngine;
using esheep::PermissionLevel;
using esheep::PreferenceEngine;
using esheep::Verdict;

class LearningTest : public QObject
{
    Q_OBJECT

private slots:
    void scoreFormula();
    void scoreClampsBadCounts();
    void thresholds();
    void actNeedsTenExamples();
    void actNeedsThePolicy();
    void observeLevelOnlyObserves();
    void outcomesUpdateThePattern();
    void rejectionIsACorrection();
    void outcomeForMissingPattern();
    void editingARuleKeepsItsCounts();
    void typesAreNormalised();
    void gapLogGroupsRepeats();
    void searchMatchesAllKeywords();
    void searchTreatsWildcardsLiterally();

private:
    QTemporaryDir m_dir;
    int m_n = 0;
    QString path() { return m_dir.filePath(QStringLiteral("l%1.sqlite").arg(++m_n)); }
};

void LearningTest::scoreFormula()
{
    QCOMPARE(PreferenceEngine::score(0, 0), 0.5);
    QCOMPARE(PreferenceEngine::score(1, 1), 2.0 / 3.0);
    QCOMPARE(PreferenceEngine::score(0, 1), 1.0 / 3.0);
    QCOMPARE(PreferenceEngine::score(3, 4), 4.0 / 6.0);
    QCOMPARE(PreferenceEngine::score(10, 10), 11.0 / 12.0);
    QCOMPARE(PreferenceEngine::score(8, 10), 9.0 / 12.0);
}

void LearningTest::scoreClampsBadCounts()
{
    QCOMPARE(PreferenceEngine::score(-3, 2), 1.0 / 4.0);  // accepts below 0 -> 0
    QCOMPARE(PreferenceEngine::score(5, 2), 3.0 / 4.0);   // accepts above total -> total
    QCOMPARE(PreferenceEngine::score(1, -1), 0.5);        // total below 0 -> 0
}

void LearningTest::thresholds()
{
    const auto approve = PermissionLevel::Approve;
    QCOMPARE(DecisionEngine::decide(0.0, 50, approve, false), Verdict::Observe);
    QCOMPARE(DecisionEngine::decide(0.59, 50, approve, false), Verdict::Observe);
    QCOMPARE(DecisionEngine::decide(0.6, 0, approve, false), Verdict::Ask);
    QCOMPARE(DecisionEngine::decide(0.89, 50, approve, false), Verdict::Ask);
    QCOMPARE(DecisionEngine::decide(std::numeric_limits<double>::quiet_NaN(), 50, approve, true), Verdict::Observe);
    QCOMPARE(QString::fromLatin1(DecisionEngine::name(Verdict::Observe)), QStringLiteral("observe"));
    QCOMPARE(QString::fromLatin1(DecisionEngine::name(Verdict::Ask)), QStringLiteral("ask"));
    QCOMPARE(QString::fromLatin1(DecisionEngine::name(Verdict::Act)), QStringLiteral("act"));
}

void LearningTest::actNeedsTenExamples()
{
    const auto automate = PermissionLevel::Automate;
    QCOMPARE(DecisionEngine::decide(0.95, 9, automate, true), Verdict::Ask);
    QCOMPARE(DecisionEngine::decide(0.95, 10, automate, true), Verdict::Act);
    QCOMPARE(DecisionEngine::decide(0.9, 10, automate, true), Verdict::Act);
    // The real score after 10 accepts in a row: 11/12, which acts.
    QCOMPARE(DecisionEngine::decide(PreferenceEngine::score(10, 10), 10, automate, true), Verdict::Act);
    // 8 of 10: 0.75, ask.
    QCOMPARE(DecisionEngine::decide(PreferenceEngine::score(8, 10), 10, automate, true), Verdict::Ask);
}

void LearningTest::actNeedsThePolicy()
{
    // Without the user's grant, or below Automate, a confident pattern only asks.
    QCOMPARE(DecisionEngine::decide(0.99, 100, PermissionLevel::Automate, false), Verdict::Ask);
    QCOMPARE(DecisionEngine::decide(0.99, 100, PermissionLevel::Approve, true), Verdict::Ask);
    QCOMPARE(DecisionEngine::decide(0.99, 100, PermissionLevel::Suggest, true), Verdict::Ask);
}

void LearningTest::observeLevelOnlyObserves()
{
    QCOMPARE(DecisionEngine::decide(0.99, 100, PermissionLevel::Observe, true), Verdict::Observe);
    QCOMPARE(DecisionEngine::decide(0.7, 5, PermissionLevel::Observe, false), Verdict::Observe);
}

void LearningTest::outcomesUpdateThePattern()
{
    Database db(QStringLiteral("l_outcomes"));
    QVERIFY(db.open(path()));
    const qint64 id = db.recordPattern(QStringLiteral("pdf"), QStringLiteral("a"), QStringLiteral("b"));
    QCOMPARE(db.pattern(id)->confidence, 0.0); // no verdict yet
    QVERIFY(PreferenceEngine::recordOutcome(&db, id, true));
    QVERIFY(PreferenceEngine::recordOutcome(&db, id, true));
    QCOMPARE(db.pattern(id)->accepts, 2);
    QCOMPARE(db.pattern(id)->total, 2);
    QCOMPARE(db.pattern(id)->confidence, 0.75);
    QVERIFY(db.events().isEmpty()); // accepts are not corrections
}

void LearningTest::rejectionIsACorrection()
{
    Database db(QStringLiteral("l_reject"));
    QVERIFY(db.open(path()));
    const qint64 id = db.recordPattern(QStringLiteral("png"), QStringLiteral("Downloads"), QStringLiteral("Pictures"));
    QVERIFY(PreferenceEngine::recordOutcome(&db, id, false));
    QCOMPARE(db.pattern(id)->accepts, 0);
    QCOMPARE(db.pattern(id)->total, 1);
    QCOMPARE(db.pattern(id)->confidence, 1.0 / 3.0);
    const QList<esheep::BehaviourEvent> events = db.events();
    QCOMPARE(events.size(), 1);
    QCOMPARE(events.first().kind, QStringLiteral("correction"));
    QCOMPARE(events.first().fileType, QStringLiteral("png"));
    QCOMPARE(events.first().destinationFolder, QStringLiteral("Pictures"));
}

void LearningTest::outcomeForMissingPattern()
{
    Database db(QStringLiteral("l_missing"));
    QVERIFY(db.open(path()));
    QVERIFY(!PreferenceEngine::recordOutcome(&db, 42, true));
    QVERIFY(!PreferenceEngine::recordOutcome(nullptr, 1, true));
    Database closed(QStringLiteral("l_closed"));
    QVERIFY(!PreferenceEngine::recordOutcome(&closed, 1, true));
}

void LearningTest::editingARuleKeepsItsCounts()
{
    Database db(QStringLiteral("l_edit"));
    QVERIFY(db.open(path()));
    const qint64 id = db.recordPattern(QStringLiteral("pdf"), QStringLiteral("a"), QStringLiteral("b"));
    QVERIFY(db.recordPattern(QStringLiteral("pdf"), QStringLiteral("a"), QStringLiteral("b")) == id); // 2 sightings
    QVERIFY(PreferenceEngine::recordOutcome(&db, id, true));
    QVERIFY(PreferenceEngine::recordOutcome(&db, id, false));
    QVERIFY(db.updatePattern(id, db.pattern(id)->confidence, true));
    QVERIFY(db.updatePatternRule(id, QStringLiteral("docx"), QStringLiteral("c")));
    const esheep::FilePattern p = *db.pattern(id);
    QCOMPARE(p.fileType, QStringLiteral("docx"));
    QCOMPARE(p.sourceFolder, QStringLiteral("a"));
    QCOMPARE(p.destinationFolder, QStringLiteral("c"));
    QCOMPARE(p.occurrences, 2);
    QCOMPARE(p.accepts, 1);
    QCOMPARE(p.total, 2);
    QVERIFY(p.confirmed);

    // No duplicate rules, no missing patterns, no empty values.
    const qint64 other = db.recordPattern(QStringLiteral("png"), QStringLiteral("a"), QStringLiteral("d"));
    QVERIFY(!db.updatePatternRule(other, QStringLiteral("docx"), QStringLiteral("c")));
    QVERIFY(db.lastError().contains(QStringLiteral("another pattern")));
    QCOMPARE(db.pattern(other)->fileType, QStringLiteral("png"));
    QVERIFY(!db.updatePatternRule(999, QStringLiteral("txt"), QStringLiteral("c")));
    QVERIFY(!db.updatePatternRule(id, QString(), QStringLiteral("c")));
}

void LearningTest::typesAreNormalised()
{
    using esheep::PatternLearner;
    QCOMPARE(PatternLearner::normaliseType(QStringLiteral("  .PDF ")), QStringLiteral("pdf"));
    QCOMPARE(PatternLearner::normaliseType(QStringLiteral("Mp3")), QStringLiteral("mp3"));
    QCOMPARE(PatternLearner::normaliseType(QStringLiteral("abcdefghij0123456789")).size(), 20);
    QVERIFY(PatternLearner::normaliseType(QStringLiteral("abcdefghij0123456789x")).isEmpty()); // 21
    QVERIFY(PatternLearner::normaliseType(QStringLiteral("..pdf")).isEmpty());  // only one dot is removed
    QVERIFY(PatternLearner::normaliseType(QStringLiteral("tar.gz")).isEmpty());
    QVERIFY(PatternLearner::normaliseType(QStringLiteral("p df")).isEmpty());
    QVERIFY(PatternLearner::normaliseType(QStringLiteral("")).isEmpty());
    QVERIFY(PatternLearner::normaliseType(QStringLiteral(".")).isEmpty());
    QVERIFY(PatternLearner::normaliseType(QStringLiteral("ex/e")).isEmpty());
}

void LearningTest::gapLogGroupsRepeats()
{
    Database db(QStringLiteral("l_gaps"));
    QVERIFY(db.open(path()));
    const QDateTime t1 = QDateTime(QDate(2026, 1, 1), QTime(10, 0), QTimeZone::UTC);
    const QDateTime t2 = t1.addDays(1);
    QVERIFY(db.noteGap(QStringLiteral("no_rule"), QStringLiteral(".pdf in Downloads"), t1));
    QVERIFY(db.noteGap(QStringLiteral("no_rule"), QStringLiteral(".pdf in Downloads"), t2));
    QVERIFY(db.noteGap(QStringLiteral("blocked"), QStringLiteral(".png to Pictures"), t1));
    QVERIFY(!db.noteGap(QString(), QStringLiteral("x")));
    const QList<esheep::GapEntry> gaps = db.gaps();
    QCOMPARE(gaps.size(), 2);
    QCOMPARE(gaps.first().kind, QStringLiteral("no_rule")); // most recent first
    QCOMPARE(gaps.first().count, 2);
    QCOMPARE(gaps.first().firstSeen, t1);
    QCOMPARE(gaps.first().lastSeen, t2);
    QCOMPARE(db.gaps(1).size(), 1);
    QVERIFY(db.clearGaps());
    QVERIFY(db.gaps().isEmpty());
}

void LearningTest::searchMatchesAllKeywords()
{
    Database db(QStringLiteral("l_search"));
    QVERIFY(db.open(path()));
    QVERIFY(db.recordMove(QStringLiteral("Moved invoice.pdf to Documents"), QStringLiteral("C:/u/Downloads/invoice.pdf"),
                          QStringLiteral("C:/u/Documents/invoice.pdf")) > 0);
    QVERIFY(db.recordPattern(QStringLiteral("pdf"), QStringLiteral("C:/u/Downloads"), QStringLiteral("C:/u/Documents")) > 0);
    QVERIFY(db.setPreference(QStringLiteral("destination"), QStringLiteral("mp3"), QStringLiteral("Music"), 0.5) > 0);
    QVERIFY(db.noteGap(QStringLiteral("no_rule"), QStringLiteral(".zip in C:/u/Downloads")));

    QCOMPARE(db.search(QStringLiteral("INVOICE")).size(), 1); // ignores case
    QCOMPARE(db.search(QStringLiteral("invoice")).first().kind, QStringLiteral("activity"));
    QCOMPARE(db.search(QStringLiteral("pdf documents")).size(), 2); // activity and pattern
    QCOMPARE(db.search(QStringLiteral("music")).first().kind, QStringLiteral("preference"));
    QCOMPARE(db.search(QStringLiteral("zip")).first().kind, QStringLiteral("gap"));
    QVERIFY(db.search(QStringLiteral("invoice music")).isEmpty()); // AND, not OR
    QVERIFY(db.search(QStringLiteral("   ")).isEmpty());
    QCOMPARE(db.search(QStringLiteral("downloads"), 2).size(), 2); // limit
}

void LearningTest::searchTreatsWildcardsLiterally()
{
    Database db(QStringLiteral("l_wild"));
    QVERIFY(db.open(path()));
    QVERIFY(db.recordMove(QStringLiteral("Moved a.txt"), QStringLiteral("x"), QStringLiteral("y")) > 0);
    QVERIFY(db.recordMove(QStringLiteral("Moved 100% done.txt"), QStringLiteral("x"), QStringLiteral("y")) > 0);
    QCOMPARE(db.search(QStringLiteral("%")).size(), 1);
    QCOMPARE(db.search(QStringLiteral("_")).size(), 0);
    QCOMPARE(db.search(QStringLiteral("' OR 1=1 --")).size(), 0); // bound, not spliced into SQL
}

QTEST_GUILESS_MAIN(LearningTest)
#include "tst_learning.moc"
