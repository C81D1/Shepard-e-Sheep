#include "intelligence/LearningGraph.h"

#include "intelligence/PreferenceEngine.h"

#include <QDir>
#include <QMap>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

namespace esheep {

namespace {

QString folderId(const QString &path)
{
    return QStringLiteral("folder:") + QDir::cleanPath(QDir::fromNativeSeparators(path));
}

QString gapLabel(const QString &kind)
{
    if (kind == QLatin1String("no_rule")) return QStringLiteral("no rule");
    if (kind == QLatin1String("blocked")) return QStringLiteral("not allowed");
    if (kind == QLatin1String("refused")) return QStringLiteral("couldn't move");
    if (kind == QLatin1String("unreadable")) return QStringLiteral("couldn't open");
    if (kind == QLatin1String("import_rejected")) return QStringLiteral("rules refused");
    return kind;
}

} // namespace

QString LearningGraph::folderLabel(const QString &path)
{
    const QString clean = QDir::cleanPath(QDir::fromNativeSeparators(path));
    const QString name = clean.section(QLatin1Char('/'), -1, -1, QString::SectionSkipEmpty);
    return name.isEmpty() ? clean : name; // a drive root gives "C:"
}

QVariantMap LearningGraphData::toMap() const
{
    QVariantList n, e;
    for (const GraphNode &g : nodes) {
        QVariantList ids;
        for (qint64 id : g.patternIds) {
            ids << id;
        }
        n << QVariantMap{{QStringLiteral("id"), g.id},         {QStringLiteral("kind"), g.kind},
                         {QStringLiteral("label"), g.label},   {QStringLiteral("detail"), g.detail},
                         {QStringLiteral("x"), g.x},           {QStringLiteral("y"), g.y},
                         {QStringLiteral("weight"), g.weight}, {QStringLiteral("patterns"), ids}};
    }
    for (const GraphEdge &g : edges) {
        e << QVariantMap{{QStringLiteral("id"), g.id},         {QStringLiteral("from"), g.from},
                         {QStringLiteral("to"), g.to},         {QStringLiteral("kind"), g.kind},
                         {QStringLiteral("weight"), g.weight}, {QStringLiteral("patternId"), g.patternId}};
    }
    return {{QStringLiteral("nodes"), n}, {QStringLiteral("edges"), e}, {QStringLiteral("truncated"), truncated}};
}

LearningGraphData LearningGraph::build(const QList<FilePattern> &patternsIn, const QList<BehaviourEvent> &events,
                                       const QList<GapEntry> &gaps)
{
    LearningGraphData out;
    QMap<QString, GraphNode> nodes; // ordered by id, so the layout is stable
    QSet<QString> sources;

    const auto ensure = [&](const QString &id, const QString &kind, const QString &label, const QString &detail) {
        if (!nodes.contains(id)) {
            GraphNode g;
            g.id = id;
            g.kind = kind;
            g.label = label;
            g.detail = detail;
            nodes.insert(id, g);
        }
        return &nodes[id];
    };
    const auto missing = [&](const QStringList &ids) {
        int n = 0;
        for (const QString &id : ids) {
            n += nodes.contains(id) ? 0 : 1;
        }
        return n;
    };

    // ---- patterns, strongest first ----
    QList<FilePattern> patterns = patternsIn;
    std::sort(patterns.begin(), patterns.end(), [](const FilePattern &a, const FilePattern &b) {
        const double sa = PreferenceEngine::score(a.accepts, a.total), sb = PreferenceEngine::score(b.accepts, b.total);
        if (sa != sb) return sa > sb;
        if (a.occurrences != b.occurrences) return a.occurrences > b.occurrences;
        return a.id < b.id;
    });
    for (const FilePattern &p : patterns) {
        const QString src = folderId(p.sourceFolder);
        const QString type = QStringLiteral("type:") + p.fileType.toLower();
        const QString dst = folderId(p.destinationFolder);
        if (nodes.size() + missing({src, type, dst}) > maxNodes || out.edges.size() + 2 > maxEdges) {
            out.truncated = true;
            continue;
        }
        ensure(src, QStringLiteral("folder"), folderLabel(p.sourceFolder),
               QDir::cleanPath(QDir::fromNativeSeparators(p.sourceFolder)))->patternIds << p.id;
        ensure(type, QStringLiteral("type"), QLatin1Char('.') + p.fileType.toLower(),
               QStringLiteral(".%1 files").arg(p.fileType.toLower()))->patternIds << p.id;
        ensure(dst, QStringLiteral("folder"), folderLabel(p.destinationFolder),
               QDir::cleanPath(QDir::fromNativeSeparators(p.destinationFolder)))->patternIds << p.id;
        sources.insert(src);
        const double score = PreferenceEngine::score(p.accepts, p.total);
        out.edges << GraphEdge{QStringLiteral("pattern:%1:in").arg(p.id), src, type, QStringLiteral("pattern"), score, p.id};
        out.edges << GraphEdge{QStringLiteral("pattern:%1:out").arg(p.id), type, dst, QStringLiteral("pattern"), score, p.id};
    }

    // ---- corrections, grouped by type and folders ----
    struct Correction {
        QString type, from, to;
        int count = 0;
    };
    QMap<QString, Correction> corrections;
    for (const BehaviourEvent &e : events) {
        if (e.kind != QLatin1String("correction") || e.fileType.isEmpty()) {
            continue;
        }
        const QString key = e.fileType.toLower() + QLatin1Char('|') + QDir::cleanPath(e.sourceFolder) + QLatin1Char('|')
                            + QDir::cleanPath(e.destinationFolder);
        Correction &c = corrections[key];
        c.type = e.fileType.toLower();
        c.from = QDir::cleanPath(e.sourceFolder);
        c.to = QDir::cleanPath(e.destinationFolder);
        ++c.count;
    }
    for (auto it = corrections.cbegin(); it != corrections.cend(); ++it) {
        const Correction &c = it.value();
        const QString id = QStringLiteral("correction:") + it.key();
        const QString typeId = QStringLiteral("type:") + c.type;
        const QString anchor = nodes.contains(typeId) ? typeId : nodes.contains(folderId(c.from)) ? folderId(c.from) : QString();
        if (anchor.isEmpty()) {
            continue; // nothing on the map to attach it to
        }
        if (nodes.size() + 1 > maxNodes || out.edges.size() + 1 > maxEdges) {
            out.truncated = true;
            continue;
        }
        ensure(id, QStringLiteral("correction"), QLatin1Char('.') + c.type,
               QStringLiteral("%1 correction%2: .%3 from %4 to %5")
                   .arg(c.count).arg(c.count == 1 ? QString() : QStringLiteral("s"), c.type, c.from, c.to));
        out.edges << GraphEdge{QStringLiteral("edge:") + id, id, anchor, QStringLiteral("correction"), 0.5, -1};
    }

    // ---- gaps, attached to the folder they mention ----
    static const QRegularExpression typeAtStart(QStringLiteral("^\\.([A-Za-z0-9]{1,20})\\b"));
    QList<GapEntry> sortedGaps = gaps;
    std::sort(sortedGaps.begin(), sortedGaps.end(), [](const GapEntry &a, const GapEntry &b) { return a.id < b.id; });
    for (const GapEntry &g : sortedGaps) {
        if (nodes.size() + 1 > maxNodes) {
            out.truncated = true;
            break;
        }
        const QString detail = QDir::fromNativeSeparators(g.detail);
        QString anchor;
        int best = 0;
        for (auto it = nodes.cbegin(); it != nodes.cend(); ++it) {
            if (it->kind == QLatin1String("folder") && it->detail.size() > best
                && detail.contains(it->detail, Qt::CaseInsensitive)) {
                anchor = it.key();
                best = int(it->detail.size());
            }
        }
        const auto m = typeAtStart.match(detail);
        const QString id = QStringLiteral("gap:%1").arg(g.id);
        ensure(id, QStringLiteral("gap"), m.hasMatch() ? QLatin1Char('.') + m.captured(1).toLower() : gapLabel(g.kind),
               QStringLiteral("%1: %2 (%3 time%4)").arg(gapLabel(g.kind), detail).arg(g.count)
                   .arg(g.count == 1 ? QString() : QStringLiteral("s")));
        if (!anchor.isEmpty()) {
            if (out.edges.size() + 1 > maxEdges) {
                out.truncated = true;
            } else {
                out.edges << GraphEdge{QStringLiteral("edge:") + id, id, anchor, QStringLiteral("gap"), 0.5, -1};
            }
        }
    }

    // ---- weights and layout ----
    for (const GraphEdge &e : std::as_const(out.edges)) {
        ++nodes[e.from].weight;
        ++nodes[e.to].weight;
    }
    QList<QStringList> columns(4);
    for (auto it = nodes.cbegin(); it != nodes.cend(); ++it) { // already in id order
        const QString &kind = it->kind;
        const int col = kind == QLatin1String("type") ? 1
                        : kind == QLatin1String("folder") ? (sources.contains(it.key()) ? 0 : 2)
                                                          : 3;
        columns[col] << it.key();
    }
    static const double xs[4] = {0.08, 0.38, 0.68, 0.92};
    for (int c = 0; c < 4; ++c) {
        const int n = int(columns[c].size());
        for (int i = 0; i < n; ++i) {
            GraphNode &g = nodes[columns[c].at(i)];
            g.x = xs[c];
            g.y = double(i + 1) / double(n + 1);
        }
    }
    out.nodes = nodes.values();
    return out;
}

} // namespace esheep
