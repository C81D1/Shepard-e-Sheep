#pragma once

#include "memory/Database.h"

#include <QList>
#include <QString>
#include <QVariantMap>

namespace esheep {

// One dot on the learning map.
struct GraphNode {
    QString id;      // stable: "folder:<path>", "type:<ext>", "gap:<id>", "correction:<type>|<from>|<to>"
    QString kind;    // "folder", "type", "gap", "correction"
    QString label;   // a folder name or a file type; never a full path
    QString detail;  // the full path or the gap's note, for the details panel
    double x = 0.0;  // 0..1
    double y = 0.0;  // 0..1
    int weight = 0;  // how many edges touch it
    QList<qint64> patternIds; // the patterns it belongs to
};

// One line on the map.
struct GraphEdge {
    QString id;
    QString from;
    QString to;
    QString kind;    // "pattern" (ink), "gap" and "correction" (dashed rose)
    double weight = 0.0; // the pattern's score; 0.5 for gaps and corrections
    qint64 patternId = -1;
};

struct LearningGraphData {
    QList<GraphNode> nodes;
    QList<GraphEdge> edges;
    bool truncated = false; // some patterns, gaps or corrections were left out

    // { nodes: [{ id, kind, label, detail, x, y, weight, patterns }],
    //   edges: [{ id, from, to, kind, weight, patternId }], truncated }
    QVariantMap toMap() const;
};

// Builds the learning map from what the database already holds: patterns
// (source folder -> type -> destination folder), corrections and gaps. Only
// types, folders and the gap notes are used; no file is opened.
//
// The layout is deterministic: source folders on the left, types in the
// middle, destination-only folders on the right and gaps and corrections at
// the far right, each column ordered by id. The strongest patterns are kept
// first when the limits are reached.
class LearningGraph {
public:
    static constexpr int maxNodes = 60;
    static constexpr int maxEdges = 120;

    static LearningGraphData build(const QList<FilePattern> &patterns, const QList<BehaviourEvent> &events,
                                   const QList<GapEntry> &gaps);

    // The label for a folder: its last part, or the path for a drive root.
    static QString folderLabel(const QString &path);
};

} // namespace esheep
