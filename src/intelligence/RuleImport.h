#pragma once

#include "filesystem/FileScanner.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace esheep {

class Database;

// One sorting rule from an imported file: files with these extensions in
// <watched folder>/<source> belong in <watched folder>/<destination>.
struct ImportedRule {
    QString name;
    QStringList extensions; // lower case, no dot
    QString source;         // relative; "." is the watched folder itself
    QString destination;    // relative, never "."

    QVariantMap toMap() const;
    static ImportedRule fromMap(const QVariantMap &m);
};

struct ImportCheck {
    bool ok = false;
    QStringList errors; // one line per problem, in plain words
    QList<ImportedRule> rules;
};

struct PracticeResult {
    bool ok = false;
    int tried = 0;
    QStringList failures;
};

// Imports sorting rules from JSON. The file is data only: it is parsed with
// QJsonDocument against a fixed, closed set of keys. Nothing in it is ever
// evaluated, run or loaded as code; any key that is not listed is rejected.
//
//   { "version": 1,
//     "description": "optional, up to 200 characters",
//     "rules": [ { "name": "PDFs to Documents",
//                  "extensions": ["pdf"],
//                  "source": "Downloads",
//                  "destination": "Documents" } ] }
class RuleImport {
public:
    static constexpr qint64 maxBytes = 256 * 1024;
    static constexpr int maxRules = 100;
    static constexpr int maxNameLength = 80;
    static constexpr int maxExtensions = 20;
    static constexpr int maxPathLength = 200;

    static ImportCheck parse(const QByteArray &json);
    // Checks the size before reading.
    static ImportCheck parseFile(const QString &path);

    // Runs each rule on sample files in practiceFolder (which must be empty
    // and not a watched folder), with the real FileOrganizer and its own
    // practice database. Only files created there are ever moved.
    static PracticeResult practise(const QList<ImportedRule> &rules, const QString &practiceFolder);

    // How many of the scanned files the rules would move. Moves nothing.
    static int preview(const QList<ImportedRule> &rules, const QStringList &watchedFolders,
                       const QList<ScannedFile> &files);

    // After the user approves: adds the rules as learned patterns in every
    // watched folder, each starting with one accepted verdict (score 0.67, so
    // "ask"). Returns how many patterns were added or updated, or -1.
    static int apply(Database *db, const QList<ImportedRule> &rules, const QStringList &watchedFolders);

    // Checks a relative folder path from a rule. Allows "." only when allowDot.
    static bool validRelativePath(const QString &path, bool allowDot, QString *why);
};

} // namespace esheep
