// The learning map: nodes and edges from patterns, corrections and gaps,
// stable ids, a deterministic layout, limits and labels without full paths.
#include "intelligence/LearningGraph.h"
#include "intelligence/PreferenceEngine.h"

#include <QtTest>

using namespace esheep;

namespace {

FilePattern pattern(qint64 id, const QString &type, const QString &from, const QString &to, int accepts = 1,
                    int total = 1)
{
    FilePattern p;
    p.id = id;
    p.fileType = type;
    p.sourceFolder = from;
    p.destinationFolder = to;
    p.accepts = accepts;
    p.total = total;
    return p;
}

BehaviourEvent correction(const QString &type, const QString &from, const QString &to)
{
    BehaviourEvent e;
    e.kind = QStringLiteral("correction");
    e.fileType = type;
    e.sourceFolder = from;
    e.destinationFolder = to;
    return e;
}

GapEntry gap(qint64 id, const QString &kind, const QString &detail)
{
    GapEntry g;
    g.id = id;
    g.kind = kind;
    g.detail = detail;
    g.count = 2;
    return g;
}

const GraphNode *node(const LearningGraphData &g, const QString &id)
{
    for (const GraphNode &n : g.nodes) {
        if (n.id == id) {
            return &n;
        }
    }
    return nullptr;
}

const QString dl = QStringLiteral("C:/Users/sam/Downloads");
const QString docs = QStringLiteral("C:/Users/sam/Documents");
const QString pics = QStringLiteral("C:/Users/sam/Pictures");

} // namespace

class LearningGraphTest : public QObject
{
    Q_OBJECT

private slots:
    void emptyInputGivesAnEmptyMap();
    void patternsBecomeFolderTypeFolder();
    void idsAreStable();
    void layoutIsDeterministicAndInRange();
    void labelsHaveNoFullPaths();
    void correctionsAndGapsAreDashedLinks();
    void limitsKeepTheStrongestPatterns();
    void mapFormHasTheKeysTheUiReads();
};

void LearningGraphTest::emptyInputGivesAnEmptyMap()
{
    const LearningGraphData g = LearningGraph::build({}, {}, {});
    QVERIFY(g.nodes.isEmpty());
    QVERIFY(g.edges.isEmpty());
    QVERIFY(!g.truncated);
    // A gap with nothing to attach to still shows, without an edge.
    const LearningGraphData lone = LearningGraph::build({}, {}, {gap(1, QStringLiteral("import_rejected"), QStringLiteral("bad file"))});
    QCOMPARE(lone.nodes.size(), 1);
    QCOMPARE(lone.nodes.first().label, QStringLiteral("rules refused"));
    QVERIFY(lone.edges.isEmpty());
}

void LearningGraphTest::patternsBecomeFolderTypeFolder()
{
    const LearningGraphData g = LearningGraph::build(
        {pattern(1, QStringLiteral("pdf"), dl, docs), pattern(2, QStringLiteral("jpg"), dl, pics)}, {}, {});
    QCOMPARE(g.nodes.size(), 5); // Downloads, Documents, Pictures, .pdf, .jpg
    QCOMPARE(g.edges.size(), 4);
    const GraphNode *d = node(g, QStringLiteral("folder:") + dl);
    QVERIFY(d);
    QCOMPARE(d->kind, QStringLiteral("folder"));
    QCOMPARE(d->weight, 2);
    QCOMPARE(d->patternIds, (QList<qint64>{1, 2}));
    QVERIFY(node(g, QStringLiteral("type:pdf")));
    for (const GraphEdge &e : g.edges) {
        QCOMPARE(e.kind, QStringLiteral("pattern"));
        QVERIFY(e.patternId == 1 || e.patternId == 2);
        QVERIFY(node(g, e.from) && node(g, e.to)); // edges only join nodes on the map
    }
    QCOMPARE(g.edges.first().weight, PreferenceEngine::score(1, 1));
}

void LearningGraphTest::idsAreStable()
{
    const QList<FilePattern> ps{pattern(7, QStringLiteral("PDF"), dl, docs)};
    const LearningGraphData a = LearningGraph::build(ps, {}, {gap(3, QStringLiteral("no_rule"), QStringLiteral(".zip in ") + dl)});
    const LearningGraphData b = LearningGraph::build(ps, {}, {gap(3, QStringLiteral("no_rule"), QStringLiteral(".zip in ") + dl)});
    QStringList ida, idb;
    for (const GraphNode &n : a.nodes) ida << n.id;
    for (const GraphNode &n : b.nodes) idb << n.id;
    QCOMPARE(ida, idb);
    QVERIFY(ida.contains(QStringLiteral("type:pdf"))); // lower case
    QVERIFY(ida.contains(QStringLiteral("gap:3")));
    QVERIFY(ida.contains(QStringLiteral("folder:") + docs));
    QCOMPARE(a.edges.first().id, QStringLiteral("pattern:7:in"));
}

void LearningGraphTest::layoutIsDeterministicAndInRange()
{
    QList<FilePattern> ps;
    for (int i = 0; i < 6; ++i) {
        ps << pattern(i + 1, QStringLiteral("t%1").arg(i), dl + QString::number(i % 2), docs + QString::number(i % 3));
    }
    const LearningGraphData a = LearningGraph::build(ps, {}, {});
    QList<FilePattern> reversed(ps.rbegin(), ps.rend());
    const LearningGraphData b = LearningGraph::build(reversed, {}, {});
    QCOMPARE(a.nodes.size(), b.nodes.size());
    for (int i = 0; i < a.nodes.size(); ++i) {
        QCOMPARE(a.nodes[i].id, b.nodes[i].id);
        QCOMPARE(a.nodes[i].x, b.nodes[i].x); // input order does not matter
        QCOMPARE(a.nodes[i].y, b.nodes[i].y);
        QVERIFY(a.nodes[i].x >= 0.0 && a.nodes[i].x <= 1.0);
        QVERIFY(a.nodes[i].y > 0.0 && a.nodes[i].y < 1.0);
    }
    // Sources left of types, types left of destination-only folders.
    QVERIFY(node(a, QStringLiteral("folder:") + dl + QStringLiteral("0"))->x < node(a, QStringLiteral("type:t0"))->x);
    QVERIFY(node(a, QStringLiteral("type:t0"))->x < node(a, QStringLiteral("folder:") + docs + QStringLiteral("0"))->x);
}

void LearningGraphTest::labelsHaveNoFullPaths()
{
    const LearningGraphData g = LearningGraph::build({pattern(1, QStringLiteral("pdf"), dl, docs)}, {},
                                                     {gap(2, QStringLiteral("refused"), QStringLiteral("in use: ") + dl)});
    for (const GraphNode &n : g.nodes) {
        QVERIFY2(!n.label.contains(QLatin1Char('/')), qPrintable(n.label));
    }
    QCOMPARE(node(g, QStringLiteral("folder:") + dl)->label, QStringLiteral("Downloads"));
    QCOMPARE(node(g, QStringLiteral("folder:") + dl)->detail, dl); // the full path only in the details
    QCOMPARE(node(g, QStringLiteral("type:pdf"))->label, QStringLiteral(".pdf"));
    QCOMPARE(LearningGraph::folderLabel(QStringLiteral("C:/")), QStringLiteral("C:"));
    QCOMPARE(LearningGraph::folderLabel(QStringLiteral("C:\\a\\b\\")), QStringLiteral("b"));
}

void LearningGraphTest::correctionsAndGapsAreDashedLinks()
{
    const LearningGraphData g = LearningGraph::build(
        {pattern(1, QStringLiteral("pdf"), dl, docs)},
        {correction(QStringLiteral("pdf"), dl, docs), correction(QStringLiteral("pdf"), dl, docs),
         correction(QStringLiteral("png"), QStringLiteral("C:/elsewhere"), pics), // nothing to attach to
         BehaviourEvent{}},
        {gap(5, QStringLiteral("no_rule"), QStringLiteral(".zip in ") + dl),
         gap(6, QStringLiteral("no_rule"), QStringLiteral(".zip in ") + dl + QStringLiteral("/Sub"))});
    const QString cid = QStringLiteral("correction:pdf|") + dl + QLatin1Char('|') + docs;
    const GraphNode *c = node(g, cid);
    QVERIFY(c);
    QCOMPARE(c->kind, QStringLiteral("correction"));
    QVERIFY(c->detail.startsWith(QStringLiteral("2 corrections")));
    QVERIFY(!node(g, QStringLiteral("correction:png|C:/elsewhere|") + pics));
    const GraphNode *z = node(g, QStringLiteral("gap:5"));
    QVERIFY(z);
    QCOMPARE(z->label, QStringLiteral(".zip"));
    QVERIFY(z->detail.startsWith(QStringLiteral("no rule: .zip in")));
    int dashed = 0;
    for (const GraphEdge &e : g.edges) {
        if (e.kind == QLatin1String("gap") || e.kind == QLatin1String("correction")) {
            ++dashed;
            QCOMPARE(e.patternId, qint64(-1));
            if (e.from == cid) QCOMPARE(e.to, QStringLiteral("type:pdf"));
            if (e.from == QLatin1String("gap:5")) QCOMPARE(e.to, QStringLiteral("folder:") + dl);
            // gap 6 names a subfolder, and the longest folder on the map that matches is Downloads
            if (e.from == QLatin1String("gap:6")) QCOMPARE(e.to, QStringLiteral("folder:") + dl);
        }
    }
    QCOMPARE(dashed, 3);
}

void LearningGraphTest::limitsKeepTheStrongestPatterns()
{
    QList<FilePattern> ps;
    for (int i = 0; i < 100; ++i) {
        // Every pattern has its own three nodes. Pattern 100 is the strongest.
        ps << pattern(i + 1, QStringLiteral("t%1").arg(i), QStringLiteral("C:/s%1").arg(i), QStringLiteral("C:/d%1").arg(i),
                      i == 99 ? 9 : 0, 9);
    }
    const LearningGraphData g = LearningGraph::build(ps, {}, {});
    QVERIFY(g.truncated);
    QVERIFY(g.nodes.size() <= LearningGraph::maxNodes);
    QVERIFY(g.edges.size() <= LearningGraph::maxEdges);
    QCOMPARE(g.nodes.size(), 60);
    QVERIFY(node(g, QStringLiteral("type:t99")));
    QVERIFY(!node(g, QStringLiteral("type:t98"))); // the weakest, highest id last

    // Edges cap: many types through the same two folders.
    QList<FilePattern> shared;
    for (int i = 0; i < 80; ++i) {
        shared << pattern(i + 1, QStringLiteral("x%1").arg(i), dl, docs);
    }
    const LearningGraphData s = LearningGraph::build(shared, {}, {});
    QVERIFY(s.truncated);
    QVERIFY(s.edges.size() <= LearningGraph::maxEdges);
    QVERIFY(s.nodes.size() <= LearningGraph::maxNodes);
}

void LearningGraphTest::mapFormHasTheKeysTheUiReads()
{
    const QVariantMap m = LearningGraph::build({pattern(1, QStringLiteral("pdf"), dl, docs)}, {}, {}).toMap();
    QCOMPARE(m.value("truncated").toBool(), false);
    const QVariantMap n = m.value("nodes").toList().first().toMap();
    for (const char *key : {"id", "kind", "label", "detail", "x", "y", "weight", "patterns"}) {
        QVERIFY2(n.contains(QLatin1String(key)), key);
    }
    const QVariantMap e = m.value("edges").toList().first().toMap();
    for (const char *key : {"id", "from", "to", "kind", "weight", "patternId"}) {
        QVERIFY2(e.contains(QLatin1String(key)), key);
    }
}

QTEST_GUILESS_MAIN(LearningGraphTest)
#include "tst_learninggraph.moc"
