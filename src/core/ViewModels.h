#pragma once

#include "memory/Database.h"

#include <QDateTime>
#include <QList>
#include <QStringList>
#include <QVariantList>

// Turns database records into the shapes the QML expects
// (docs/UI_INTEGRATION.md section 5.1 for keys, 5.2 for the enum strings).
// Pure functions: `now` is passed in so tests do not depend on the clock.
// Times are shown in local time.
namespace esheep::views {

// { id, from, to, count, confidence, confirmed }, most occurrences first.
QVariantList learnedPatterns(const QList<FilePattern> &patterns);

// Mean confidence (0..1), or 0 when there are no patterns.
double learningConfidence(const QList<FilePattern> &patterns);

// Patterns seen within the last 7 days.
int patternsThisWeek(const QList<FilePattern> &patterns, const QDateTime &now);

// Activity page: { id, time, text, kind, undone, canUndo }, newest first.
// kind is "tidy", "skip" or "alert". canUndo is true for completed moves.
QVariantList activityLog(const QList<ActionRecord> &actions, const QDateTime &now);

// Home "Recent actions": { id, time, text, kind }, kind "done" or "skip".
QVariantList recentActions(const QList<ActionRecord> &actions, const QDateTime &now, int limit = 3);

// The Ledger: [{ day, date, items: [{ id, time, text, undone, canUndo }] }],
// grouped by local day, newest first. date is "yyyy-MM-dd".
QVariantList ledgerHistory(const QList<ActionRecord> &actions, const QDateTime &now);

// Activity "While you were away": counts from the last 24 hours, for example
// "Moved 3 files", "Set aside 1 file for review", "Put 1 file back".
// Empty when nothing happened.
QVariantList activitySummary(const QList<ActionRecord> &actions, const QDateTime &now);

// The Notebook's watched folders: { path, note }.
QVariantList watchedFolders(const QStringList &paths);

// "09:14", "Yesterday 17:40" or "3 Nov 17:40", relative to now.
QString shortTime(const QDateTime &when, const QDateTime &now);

// "Today", "Yesterday" or a weekday and date such as "Monday 3 Nov".
QString dayLabel(const QDate &day, const QDate &today);

} // namespace esheep::views
