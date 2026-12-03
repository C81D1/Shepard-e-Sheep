#pragma once

#include "security/PermissionPolicy.h"

#include <QDateTime>
#include <QString>
#include <QVariantMap>

namespace esheep {

class Database;

// Builds a Markdown summary of what the sheep has learned, for handing to Kiro
// (or a person) when something needs fixing or extending.
//
// It is built from the database and settings only. It never opens a user
// file, so it holds no file contents. Settings whose names look secret (key,
// token, secret, password) are shown as "(redacted)", and the home folder is
// written as "~".
class Handoff {
public:
    // home: the folder to show as "~"; empty means QDir::homePath().
    // now: the time written in the header; invalid means the current time.
    static QString build(const Database *db, PermissionLevel level, const QVariantMap &settings,
                         const QString &home = {}, const QDateTime &now = {});

    // The same facts as build(), as JSON for programs (indented, UTF-8 text).
    // Fields are described in HandoffDocs::guide(). "format_version" changes
    // only when a field is renamed, removed or changes meaning.
    static constexpr int jsonFormatVersion = 1;
    static QString buildJson(const Database *db, PermissionLevel level, const QVariantMap &settings,
                             const QString &home = {}, const QDateTime &now = {});

    // True if a setting name looks like it holds a secret.
    static bool looksSecret(const QString &key);

    // Replaces a leading home folder with "~" (forward slashes).
    static QString tidyPath(const QString &path, const QString &home);
};

} // namespace esheep
