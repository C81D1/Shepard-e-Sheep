#include "core/ViewModels.h"

#include <QLocale>
#include <QVariantMap>

namespace esheep::views {

namespace {

// Fixed English text so the UI and tests do not depend on the system locale.
const QLocale &english()
{
    static const QLocale l(QLocale::English, QLocale::UnitedKingdom);
    return l;
}

QString activityKind(ActionStatus status)
{
    switch (status) {
    case ActionStatus::Completed:
    case ActionStatus::Undone:
        return QStringLiteral("tidy");
    case ActionStatus::Failed:
        return QStringLiteral("alert");
    case ActionStatus::Proposed:
    case ActionStatus::Rejected:
        return QStringLiteral("skip");
    }
    return QStringLiteral("skip");
}

QString recentKind(ActionStatus status)
{
    return status == ActionStatus::Completed || status == ActionStatus::Undone ? QStringLiteral("done")
                                                                               : QStringLiteral("skip");
}

// A completed move with both paths can be moved back (FileOrganizer::undo).
bool canUndo(const ActionRecord &a)
{
    return a.status == ActionStatus::Completed && a.kind == QLatin1String("move") && !a.sourcePath.isEmpty()
           && !a.destinationPath.isEmpty();
}

} // namespace

QString shortTime(const QDateTime &when, const QDateTime &now)
{
    const QDateTime local = when.toLocalTime();
    const QDate today = now.toLocalTime().date();
    const QString clock = english().toString(local.time(), QStringLiteral("HH:mm"));
    if (local.date() == today) {
        return clock;
    }
    if (local.date() == today.addDays(-1)) {
        return QStringLiteral("Yesterday ") + clock;
    }
    return english().toString(local.date(), QStringLiteral("d MMM")) + QLatin1Char(' ') + clock;
}

QString dayLabel(const QDate &day, const QDate &today)
{
    if (day == today) {
        return QStringLiteral("Today");
    }
    if (day == today.addDays(-1)) {
        return QStringLiteral("Yesterday");
    }
    return english().toString(day, QStringLiteral("dddd d MMM"));
}

QVariantList learnedPatterns(const QList<FilePattern> &patterns)
{
    QVariantList out;
    for (const FilePattern &p : patterns) {
        out.append(QVariantMap{
            {QStringLiteral("id"), p.id},
            {QStringLiteral("from"), p.fileType},
            {QStringLiteral("to"), p.destinationFolder},
            {QStringLiteral("count"), p.occurrences},
            {QStringLiteral("confidence"), p.confidence},
            {QStringLiteral("confirmed"), p.confirmed},
        });
    }
    return out;
}

double learningConfidence(const QList<FilePattern> &patterns)
{
    if (patterns.isEmpty()) {
        return 0.0;
    }
    double sum = 0.0;
    for (const FilePattern &p : patterns) {
        sum += p.confidence;
    }
    return sum / double(patterns.size());
}

int patternsThisWeek(const QList<FilePattern> &patterns, const QDateTime &now)
{
    const QDateTime since = now.addDays(-7);
    int n = 0;
    for (const FilePattern &p : patterns) {
        if (p.lastSeen.isValid() && p.lastSeen >= since) {
            ++n;
        }
    }
    return n;
}

QVariantList activityLog(const QList<ActionRecord> &actions, const QDateTime &now)
{
    QVariantList out;
    for (const ActionRecord &a : actions) {
        out.append(QVariantMap{
            {QStringLiteral("id"), a.id},
            {QStringLiteral("time"), shortTime(a.createdAt, now)},
            {QStringLiteral("text"), a.summary},
            {QStringLiteral("kind"), activityKind(a.status)},
            {QStringLiteral("undone"), a.status == ActionStatus::Undone},
            {QStringLiteral("canUndo"), canUndo(a)},
        });
    }
    return out;
}

QVariantList recentActions(const QList<ActionRecord> &actions, const QDateTime &now, int limit)
{
    QVariantList out;
    for (const ActionRecord &a : actions) {
        if (limit > 0 && out.size() >= limit) {
            break;
        }
        out.append(QVariantMap{
            {QStringLiteral("id"), a.id},
            {QStringLiteral("time"), shortTime(a.createdAt, now)},
            {QStringLiteral("text"), a.summary},
            {QStringLiteral("kind"), recentKind(a.status)},
        });
    }
    return out;
}

QVariantList ledgerHistory(const QList<ActionRecord> &actions, const QDateTime &now)
{
    // actions arrive newest first, so days come out newest first too.
    const QDate today = now.toLocalTime().date();
    QVariantList groups;
    QDate current;
    QVariantList items;
    const auto flush = [&]() {
        if (current.isValid()) {
            groups.append(QVariantMap{
                {QStringLiteral("day"), dayLabel(current, today)},
                {QStringLiteral("date"), current.toString(Qt::ISODate)},
                {QStringLiteral("items"), items},
            });
        }
        items.clear();
    };
    for (const ActionRecord &a : actions) {
        const QDateTime local = a.createdAt.toLocalTime();
        if (local.date() != current) {
            flush();
            current = local.date();
        }
        items.append(QVariantMap{
            {QStringLiteral("id"), a.id},
            {QStringLiteral("time"), english().toString(local.time(), QStringLiteral("HH:mm"))},
            {QStringLiteral("text"), a.summary},
            {QStringLiteral("undone"), a.status == ActionStatus::Undone},
            {QStringLiteral("canUndo"), canUndo(a)},
        });
    }
    flush();
    return groups;
}

QVariantList activitySummary(const QList<ActionRecord> &actions, const QDateTime &now)
{
    const QDateTime since = now.addSecs(-24 * 60 * 60);
    int moved = 0, review = 0, undone = 0, failed = 0;
    for (const ActionRecord &a : actions) {
        if (a.createdAt < since) {
            continue;
        }
        if (a.status == ActionStatus::Undone) {
            ++undone;
        } else if (a.status == ActionStatus::Failed) {
            ++failed;
        } else if (a.status == ActionStatus::Completed) {
            const bool toReview = a.destinationPath.contains(QStringLiteral("/eSheep Review/"), Qt::CaseInsensitive);
            ++(toReview ? review : moved);
        }
    }
    const auto files = [](int n) { return n == 1 ? QStringLiteral("1 file") : QStringLiteral("%1 files").arg(n); };
    QVariantList out;
    if (moved > 0) {
        out << QStringLiteral("Moved %1").arg(files(moved));
    }
    if (review > 0) {
        out << QStringLiteral("Set aside %1 for review").arg(files(review));
    }
    if (undone > 0) {
        out << QStringLiteral("Put %1 back when you asked").arg(files(undone));
    }
    if (failed > 0) {
        out << QStringLiteral("Couldn't move %1").arg(files(failed));
    }
    return out;
}

QVariantList watchedFolders(const QStringList &paths)
{
    QVariantList out;
    for (const QString &p : paths) {
        out.append(QVariantMap{{QStringLiteral("path"), p}, {QStringLiteral("note"), QString()}});
    }
    return out;
}

} // namespace esheep::views
