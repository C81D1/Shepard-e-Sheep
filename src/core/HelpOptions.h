#pragma once

#include <QVariantList>
#include <QVariantMap>

// "Let me help": what needs the user most right now, best first.
//
// Pure: it ranks the lists the Backend already holds (the same keys the QML
// reads), so the order can be tested without a real full drive or a real
// suspicious file. Order:
//   1. security warnings (rose before wheat),
//   2. a nearly full drive,
//   3. files ready to tidy,
//   4. loose files with no rule (at most maxLoose),
//   5. duplicates.
//
// Each item: { key, kind, text, tone, page, index }
//   key   stable id, used to re-check an item before acting on it
//         ("flag:<flag key>", "space", "tidy:<pattern id>", "loose:<path>",
//          "duplicates")
//   kind  "security", "space", "tidy", "loose", "duplicates"
//   text  what the sheep says; specific (names, counts, folders), and a
//         warning says "looks suspicious", never that a file is malicious
//   tone  a speech-bubble kind ("concerned", "curious", "info")
//   page  the Shepard page that shows it (2 Files, 3 System, 4 Security)
//   index the item's position in its source list
namespace esheep::help {

QVariantList rank(const QVariantList &flaggedItems, bool lowSpace, const QVariantMap &storage,
                  const QVariantList &toTidy, const QVariantList &looseFiles, const QVariantList &duplicates,
                  int maxLoose = 3);

} // namespace esheep::help
