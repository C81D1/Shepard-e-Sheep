#pragma once

#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>

namespace esheep {

class Database;

// The user-facing settings shown in Shepard and the Notebook: their keys,
// types, defaults and validation, in one place. Values are stored in the
// settings table under "ui.<key>".
//
// Kinds:
//   Bool   a toggle; QML sends true/false
//   Level  a three-stop slider; 0, 1 or 2
//   Name   the sheep's name; 1-40 characters after trimming
//   Paths  the watched folders; a list of non-empty strings, no duplicates
class UiSettings {
public:
    enum class Kind { Bool, Level, Name, Paths };

    static constexpr const char *storagePrefix = "ui.";
    static constexpr int maxNameLength = 40;

    // Every known key, in a stable order.
    static QStringList keys();
    static bool isKnown(const QString &key);
    static Kind kind(const QString &key);

    // All keys with their default values (the values the UI showed before
    // settings were stored).
    static QVariantMap defaults();

    // Checks a value from the UI and puts the stored form in *normalized.
    // Returns false for unknown keys, wrong types or out-of-range values.
    static bool validate(const QString &key, const QVariant &value, QVariant *normalized);

    // All settings: stored values where present and valid, defaults otherwise.
    // db may be null or closed, which gives the defaults.
    static QVariantMap load(const Database *db);

    // Validates, then stores. Returns false if invalid or if db is null,
    // closed or the write fails.
    static bool save(Database *db, const QString &key, const QVariant &value);
};

} // namespace esheep
