#pragma once

#include "security/PermissionPolicy.h"

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace esheep {

class Database;

// The Kiro handoff as a folder of files: the data (Markdown and JSON) and the
// documents that explain what the data means.
//
//   kiro-handoff.md    the data, for people (same text as the Intelligence page)
//   kiro-handoff.json  the same data, for programs (Handoff::buildJson)
//   GUIDE.md           how to read each section and field, with the score maths
//   GLOSSARY.md        every term, value, setting and gap kind
//   KIRO_TASKS.md      what to do with each kind of finding, and the safety rules
//
// The documents are text built into the program. Numbers in them (thresholds,
// schema and format versions, level names, setting keys) come from the same
// constants and tables the app uses, so they cannot drift from the code.
class HandoffDocs {
public:
    static QString guide();
    static QString glossary();
    static QString tasks();

    // ---- asking Kiro for rules from inside the app ----
    // The steering text, with the front matter Kiro needs to always load it.
    // It is written to <workspace>/.kiro/steering/esheep-rules.md.
    static QString rulesSteering();
    // The same instructions without front matter.
    static QString rulesInstructions();
    // Writes the steering file into a workspace folder for Kiro to start in.
    // Only that one file is created or replaced. Returns false on failure.
    static bool writeWorkspace(const QString &workspaceFolder);
    // One message for a headless Kiro: the instructions, the handoff JSON,
    // the guide and the glossary. Holds no file contents and no secrets.
    static QString rulesPrompt(const Database *db, PermissionLevel level, const QVariantMap &settings,
                               const QString &home = {}, const QDateTime &now = {});

    // File names, in the order they are written.
    static QStringList fileNames();

    struct Result {
        bool ok = false;
        QString error;
        QStringList files; // full paths of the files written
    };

    // Writes all five files into folder (created if needed). Each file is
    // written whole or not at all. Existing files with these names are
    // replaced; nothing else in the folder is touched.
    static Result writeBundle(const Database *db, PermissionLevel level, const QVariantMap &settings,
                              const QString &folder, const QString &home = {}, const QDateTime &now = {});
};

} // namespace esheep
