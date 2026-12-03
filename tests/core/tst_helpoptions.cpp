// "Let me help": the ranking, the wording and the keys used to re-check items.
#include "core/HelpOptions.h"

#include <QtTest>

using esheep::help::rank;

namespace {

QVariantMap flag(const QString &name, const QString &severity)
{
    return {{"name", name}, {"severity", severity}, {"key", "C:/x/" + name + "|k"}, {"path", "C:/x/" + name}};
}

QVariantMap group(const QStringList &paths, const QString &type, const QString &to, int patternId)
{
    return {{"paths", paths}, {"type", type}, {"to", to}, {"patternId", patternId}, {"destination", "C:/x/" + to}};
}

QVariantMap loose(const QString &name)
{
    return {{"name", name}, {"path", "C:/x/" + name}};
}

QStringList kinds(const QVariantList &items)
{
    QStringList out;
    for (const QVariant &v : items) {
        out << v.toMap().value("kind").toString();
    }
    return out;
}

QStringList texts(const QVariantList &items)
{
    QStringList out;
    for (const QVariant &v : items) {
        out << v.toMap().value("text").toString();
    }
    return out;
}

const QVariantMap storage{{"freeText", "4.0 GB free on C:"}};

} // namespace

class HelpOptionsTest : public QObject
{
    Q_OBJECT

private slots:
    void nothingToDo();
    void rankingOrder();
    void suspiciousBeforeWorthALook();
    void tidyWordingIsSpecific();
    void looseFilesAreCapped();
    void keysAndPages();
    void warningsSayLooksSuspicious();
};

void HelpOptionsTest::nothingToDo()
{
    QVERIFY(rank({}, false, {}, {}, {}, {}).isEmpty());
    QVERIFY(rank({}, false, storage, {}, {}, {}).isEmpty()); // room to spare is not news
}

void HelpOptionsTest::rankingOrder()
{
    // Given in reverse, ranked: security, space, tidy, loose, duplicates.
    const QVariantList items = rank({flag("setup.exe", "wheat")}, true, storage,
                                    {group({"C:/x/a.pdf", "C:/x/b.pdf"}, "pdf", "Documents", 4)},
                                    {loose("notes.txt")}, {QVariantMap{{"keep", "C:/x/p.jpg"}}});
    QCOMPARE(kinds(items), (QStringList{"security", "space", "tidy", "loose", "duplicates"}));
    for (int i = 0; i < items.size(); ++i) {
        QVERIFY(!items.at(i).toMap().value("text").toString().isEmpty());
    }
}

void HelpOptionsTest::suspiciousBeforeWorthALook()
{
    const QVariantList items = rank({flag("setup.exe", "wheat"), flag("invoice.pdf.exe", "rose"), flag("run.ps1", "wheat")},
                                    false, {}, {}, {}, {});
    QCOMPARE(texts(items).first(), QStringLiteral("invoice.pdf.exe looks suspicious. Want a look?"));
    QCOMPARE(items.at(0).toMap().value("index").toInt(), 1); // still points at the right flag
    QCOMPARE(items.at(1).toMap().value("index").toInt(), 0);
    QCOMPARE(items.at(2).toMap().value("index").toInt(), 2);
}

void HelpOptionsTest::tidyWordingIsSpecific()
{
    const QVariantList items = rank({}, false, {},
                                    {group({"C:/x/a.pdf", "C:/x/b.pdf", "C:/x/c.pdf"}, "pdf", "Documents", 4),
                                     group({"C:/x/Downloads/report.docx"}, "docx", "Papers", 5)},
                                    {}, {});
    QCOMPARE(texts(items), (QStringList{"Move 3 .pdf files to Documents?", "Move report.docx to Papers?"}));
    QCOMPARE(items.at(1).toMap().value("index").toInt(), 1);
}

void HelpOptionsTest::looseFilesAreCapped()
{
    QVariantList many;
    for (int i = 0; i < 10; ++i) {
        many << loose(QStringLiteral("f%1.txt").arg(i));
    }
    const QVariantList items = rank({}, false, {}, {}, many, {});
    QCOMPARE(items.size(), 3);
    QCOMPARE(texts(items).first(), QStringLiteral("I don't know where f0.txt goes. Show me?"));
    QCOMPARE(rank({}, false, {}, {}, many, {}, 5).size(), 5);
}

void HelpOptionsTest::keysAndPages()
{
    const QVariantList items = rank({flag("setup.exe", "wheat")}, true, storage,
                                    {group({"C:/x/a.pdf"}, "pdf", "Documents", 4)}, {loose("notes.txt")},
                                    {QVariantMap{}, QVariantMap{}});
    QStringList keys;
    QList<int> pages;
    for (const QVariant &v : items) {
        keys << v.toMap().value("key").toString();
        pages << v.toMap().value("page").toInt();
    }
    QCOMPARE(keys, (QStringList{"flag:C:/x/setup.exe|k", "space", "tidy:4", "loose:C:/x/notes.txt", "duplicates"}));
    QCOMPARE(pages, (QList<int>{4, 3, 2, 2, 2}));
    QCOMPARE(texts(items).at(1), QStringLiteral("Nearly out of room: 4.0 GB free on C:. Want to see the big files?"));
    QCOMPARE(texts(items).last(), QStringLiteral("I found 2 sets of identical files. Want a look?"));
}

void HelpOptionsTest::warningsSayLooksSuspicious()
{
    const QVariantList items = rank({flag("invoice.pdf.exe", "rose")}, false, {}, {}, {}, {});
    const QString text = texts(items).first();
    QVERIFY(text.contains(QStringLiteral("looks suspicious")));
    for (const char *word : {"malware", "virus", "malicious", "dangerous", "infected"}) {
        QVERIFY2(!text.contains(QLatin1String(word), Qt::CaseInsensitive), word);
    }
    QCOMPARE(items.first().toMap().value("tone").toString(), QStringLiteral("concerned"));
}

QTEST_GUILESS_MAIN(HelpOptionsTest)
#include "tst_helpoptions.moc"
