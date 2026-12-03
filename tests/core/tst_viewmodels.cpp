// views: database records -> the shapes the QML reads (UI_INTEGRATION 5.1/5.2).
#include "core/ViewModels.h"

#include <QSet>
#include <QTimeZone>
#include <QtTest>

using namespace esheep;

namespace {

// A fixed "now" at local noon, so day boundaries are predictable.
QDateTime noonToday()
{
    return QDateTime(QDate(2026, 11, 18), QTime(12, 0), QTimeZone::LocalTime).toUTC();
}

ActionRecord move(qint64 id, const QDateTime &at, ActionStatus status, const QString &summary)
{
    ActionRecord a;
    a.id = id;
    a.createdAt = at;
    a.kind = QStringLiteral("move");
    a.status = status;
    a.summary = summary;
    a.sourcePath = QStringLiteral("a");
    a.destinationPath = QStringLiteral("b");
    return a;
}

QSet<QString> keysOf(const QVariant &v)
{
    const QStringList k = v.toMap().keys();
    return QSet<QString>(k.begin(), k.end());
}

} // namespace

class ViewModelsTest : public QObject
{
    Q_OBJECT

private slots:
    void learnedPatternsShape();
    void confidenceSummary();
    void activityLogShapeAndKinds();
    void recentActionsLimitAndKinds();
    void ledgerGroupsByDay();
    void timesAndDayLabels();
    void watchedFoldersShape();
    void emptyInputsGiveEmptyLists();
};

void ViewModelsTest::learnedPatternsShape()
{
    FilePattern p;
    p.id = 7;
    p.fileType = QStringLiteral("pdf");
    p.sourceFolder = QStringLiteral("Downloads");
    p.destinationFolder = QStringLiteral("Documents");
    p.occurrences = 8;
    p.confidence = 0.8;
    p.confirmed = true;
    const QVariantList out = views::learnedPatterns({p});
    QCOMPARE(out.size(), 1);
    const QVariantMap m = out.first().toMap();
    QCOMPARE(keysOf(m), (QSet<QString>{"id", "from", "to", "count", "confidence", "confirmed"}));
    QCOMPARE(m.value("id").toLongLong(), qint64(7));
    QCOMPARE(m.value("from").toString(), QStringLiteral("pdf"));
    QCOMPARE(m.value("to").toString(), QStringLiteral("Documents"));
    QCOMPARE(m.value("count").toInt(), 8);
    QCOMPARE(m.value("confidence").toDouble(), 0.8);
    QCOMPARE(m.value("confirmed").toBool(), true);
}

void ViewModelsTest::confidenceSummary()
{
    QCOMPARE(views::learningConfidence({}), 0.0);
    FilePattern a, b, old;
    a.confidence = 0.2;
    a.lastSeen = noonToday().addDays(-1);
    b.confidence = 0.8;
    b.lastSeen = noonToday();
    old.confidence = 0.5;
    old.lastSeen = noonToday().addDays(-30);
    QCOMPARE(views::learningConfidence({a, b}), 0.5);
    QCOMPARE(views::patternsThisWeek({a, b, old}, noonToday()), 2);
    FilePattern never; // no lastSeen
    QCOMPARE(views::patternsThisWeek({never}, noonToday()), 0);
}

void ViewModelsTest::activityLogShapeAndKinds()
{
    const QDateTime now = noonToday();
    const QVariantList out = views::activityLog({
        move(1, now.addSecs(-60), ActionStatus::Completed, "done"),
        move(2, now.addSecs(-120), ActionStatus::Undone, "undone"),
        move(3, now.addSecs(-180), ActionStatus::Failed, "failed"),
        move(4, now.addSecs(-240), ActionStatus::Rejected, "rejected"),
        move(5, now.addSecs(-300), ActionStatus::Proposed, "proposed"),
    }, now);
    QCOMPARE(out.size(), 5);
    QCOMPARE(keysOf(out[0]), (QSet<QString>{"id", "time", "text", "kind", "undone", "canUndo"}));
    const QStringList kinds{"tidy", "tidy", "alert", "skip", "skip"};
    const QSet<QString> allowed{"tidy", "learn", "skip", "alert"}; // section 5.2
    for (int i = 0; i < out.size(); ++i) {
        const QVariantMap m = out[i].toMap();
        QCOMPARE(m.value("kind").toString(), kinds[i]);
        QVERIFY(allowed.contains(m.value("kind").toString()));
        QCOMPARE(m.value("undone").toBool(), i == 1);
        QCOMPARE(m.value("canUndo").toBool(), i == 0); // only the completed move
    }
    QCOMPARE(out[0].toMap().value("text").toString(), QStringLiteral("done"));
}

void ViewModelsTest::recentActionsLimitAndKinds()
{
    const QDateTime now = noonToday();
    QList<ActionRecord> list;
    for (int i = 0; i < 5; ++i) {
        list << move(i, now.addSecs(-60 * i), i == 1 ? ActionStatus::Rejected : ActionStatus::Completed, "x");
    }
    const QVariantList out = views::recentActions(list, now);
    QCOMPARE(out.size(), 3);
    QCOMPARE(keysOf(out[0]), (QSet<QString>{"id", "time", "text", "kind"}));
    QCOMPARE(out[0].toMap().value("kind").toString(), QStringLiteral("done"));
    QCOMPARE(out[1].toMap().value("kind").toString(), QStringLiteral("skip"));
    QCOMPARE(views::recentActions(list, now, 0).size(), 5);
}

void ViewModelsTest::ledgerGroupsByDay()
{
    const QDateTime now = noonToday();
    const QVariantList out = views::ledgerHistory({
        move(1, now.addSecs(-3600), ActionStatus::Completed, "today 2"),
        move(2, now.addSecs(-7200), ActionStatus::Undone, "today 1"),
        move(3, now.addDays(-1), ActionStatus::Completed, "yesterday"),
        move(4, now.addDays(-5), ActionStatus::Completed, "earlier"),
    }, now);
    QCOMPARE(out.size(), 3);
    const QVariantMap today = out[0].toMap();
    QCOMPARE(keysOf(today), (QSet<QString>{"day", "date", "items"}));
    QCOMPARE(today.value("day").toString(), QStringLiteral("Today"));
    QCOMPARE(today.value("date").toString(), QStringLiteral("2026-11-18"));
    const QVariantList items = today.value("items").toList();
    QCOMPARE(items.size(), 2);
    QCOMPARE(keysOf(items[0]), (QSet<QString>{"id", "time", "text", "undone", "canUndo"}));
    QCOMPARE(items[0].toMap().value("text").toString(), QStringLiteral("today 2"));
    QCOMPARE(items[1].toMap().value("undone").toBool(), true);
    QCOMPARE(out[1].toMap().value("day").toString(), QStringLiteral("Yesterday"));
    QCOMPARE(out[2].toMap().value("day").toString(), QStringLiteral("Friday 13 Nov"));
    QCOMPARE(out[2].toMap().value("date").toString(), QStringLiteral("2026-11-13"));
}

void ViewModelsTest::timesAndDayLabels()
{
    const QDateTime now = noonToday();
    const QDateTime at0914 = QDateTime(QDate(2026, 11, 18), QTime(9, 14), QTimeZone::LocalTime);
    QCOMPARE(views::shortTime(at0914, now), QStringLiteral("09:14"));
    QCOMPARE(views::shortTime(at0914.addDays(-1), now), QStringLiteral("Yesterday 09:14"));
    QCOMPARE(views::shortTime(at0914.addDays(-15), now), QStringLiteral("3 Nov 09:14"));
    const QDate today(2026, 11, 18);
    QCOMPARE(views::dayLabel(today, today), QStringLiteral("Today"));
    QCOMPARE(views::dayLabel(today.addDays(-1), today), QStringLiteral("Yesterday"));
    QCOMPARE(views::dayLabel(today.addDays(-2), today), QStringLiteral("Monday 16 Nov"));
}

void ViewModelsTest::watchedFoldersShape()
{
    const QVariantList out = views::watchedFolders({QStringLiteral("C:/A"), QStringLiteral("D:/B")});
    QCOMPARE(out.size(), 2);
    QCOMPARE(keysOf(out[0]), (QSet<QString>{"path", "note"}));
    QCOMPARE(out[1].toMap().value("path").toString(), QStringLiteral("D:/B"));
}

void ViewModelsTest::emptyInputsGiveEmptyLists()
{
    QVERIFY(views::learnedPatterns({}).isEmpty());
    QVERIFY(views::activityLog({}, noonToday()).isEmpty());
    QVERIFY(views::recentActions({}, noonToday()).isEmpty());
    QVERIFY(views::ledgerHistory({}, noonToday()).isEmpty());
    QVERIFY(views::watchedFolders({}).isEmpty());
}

QTEST_GUILESS_MAIN(ViewModelsTest)
#include "tst_viewmodels.moc"
