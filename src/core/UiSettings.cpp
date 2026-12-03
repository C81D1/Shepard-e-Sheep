#include "core/UiSettings.h"

#include "memory/Database.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QMetaType>

namespace esheep {

namespace {

struct Entry {
    const char *key;
    UiSettings::Kind kind;
    QVariant fallback;
};

// The single list of settings. Defaults match what the UI showed before
// Phase 3 stored anything.
const QList<Entry> &entries()
{
    using K = UiSettings::Kind;
    static const QList<Entry> list{
        // sheep behaviour
        {"wander", K::Bool, true},
        {"sleep_when_idle", K::Bool, true},
        {"react_to_clicks", K::Bool, true},
        {"sit_when_panel_opens", K::Bool, false},
        // animation and movement
        {"animation_frequency", K::Level, 1},
        {"blinking", K::Bool, true},
        {"movement", K::Level, 1},
        {"step_aside_fullscreen", K::Bool, true},
        {"calm_motion", K::Bool, false},
        // learning
        {"proactiveness", K::Level, 1},
        {"learn_from_moves", K::Bool, true},
        {"suggest_destinations", K::Bool, true},
        {"always_ask", K::Bool, true},
        // notifications
        {"speech_bubbles", K::Bool, true},
        {"sounds", K::Bool, false},
        {"quiet_hours", K::Bool, true},
        {"chatter", K::Level, 1},
        // privacy
        {"keep_local", K::Bool, true},
        {"never_read_contents", K::Bool, true},
        {"forget_after_30_days", K::Bool, false},
        // appearance and identity
        {"character_size", K::Level, 1},
        {"sheep_name", K::Name, QStringLiteral("Shepard")},
        {"watched_folders", K::Paths, QStringList{}},
    };
    return list;
}

const Entry *find(const QString &key)
{
    for (const Entry &e : entries()) {
        if (key == QLatin1String(e.key)) {
            return &e;
        }
    }
    return nullptr;
}

QString storageKey(const QString &key)
{
    return QString::fromLatin1(UiSettings::storagePrefix) + key;
}

// Stored text -> value, for one kind. Returns an invalid QVariant if the text
// is not a valid stored form.
QVariant parseStored(UiSettings::Kind kind, const QString &text)
{
    switch (kind) {
    case UiSettings::Kind::Bool:
        if (text == QLatin1String("true")) {
            return true;
        }
        if (text == QLatin1String("false")) {
            return false;
        }
        return {};
    case UiSettings::Kind::Level: {
        bool ok = false;
        const int v = text.toInt(&ok);
        return ok && v >= 0 && v <= 2 ? QVariant(v) : QVariant();
    }
    case UiSettings::Kind::Name: {
        QVariant normalized;
        return UiSettings::validate(QStringLiteral("sheep_name"), text, &normalized) ? normalized : QVariant();
    }
    case UiSettings::Kind::Paths: {
        QJsonParseError error{};
        const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &error);
        if (error.error != QJsonParseError::NoError || !doc.isArray()) {
            return {};
        }
        QVariant normalized;
        return UiSettings::validate(QStringLiteral("watched_folders"), doc.array().toVariantList(), &normalized)
                   ? normalized
                   : QVariant();
    }
    }
    return {};
}

QString toStored(UiSettings::Kind kind, const QVariant &normalized)
{
    switch (kind) {
    case UiSettings::Kind::Bool:
        return normalized.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    case UiSettings::Kind::Level:
        return QString::number(normalized.toInt());
    case UiSettings::Kind::Name:
        return normalized.toString();
    case UiSettings::Kind::Paths:
        return QString::fromUtf8(
            QJsonDocument(QJsonArray::fromStringList(normalized.toStringList())).toJson(QJsonDocument::Compact));
    }
    return {};
}

} // namespace

QStringList UiSettings::keys()
{
    QStringList out;
    for (const Entry &e : entries()) {
        out << QString::fromLatin1(e.key);
    }
    return out;
}

bool UiSettings::isKnown(const QString &key)
{
    return find(key) != nullptr;
}

UiSettings::Kind UiSettings::kind(const QString &key)
{
    const Entry *e = find(key);
    return e ? e->kind : Kind::Bool;
}

QVariantMap UiSettings::defaults()
{
    QVariantMap out;
    for (const Entry &e : entries()) {
        out.insert(QString::fromLatin1(e.key), e.fallback);
    }
    return out;
}

bool UiSettings::validate(const QString &key, const QVariant &value, QVariant *normalized)
{
    const Entry *e = find(key);
    if (!e) {
        return false;
    }
    QVariant result;
    switch (e->kind) {
    case Kind::Bool:
        if (value.typeId() != QMetaType::Bool) {
            return false;
        }
        result = value.toBool();
        break;
    case Kind::Level: {
        // QML numbers arrive as double or int; accept whole numbers 0..2 only.
        const int type = value.typeId();
        if (type != QMetaType::Int && type != QMetaType::Double && type != QMetaType::LongLong) {
            return false;
        }
        const double d = value.toDouble();
        if (d != static_cast<int>(d) || d < 0 || d > 2) {
            return false;
        }
        result = static_cast<int>(d);
        break;
    }
    case Kind::Name: {
        if (value.typeId() != QMetaType::QString) {
            return false;
        }
        const QString name = value.toString().trimmed();
        if (name.isEmpty() || name.size() > maxNameLength) {
            return false;
        }
        result = name;
        break;
    }
    case Kind::Paths: {
        const int type = value.typeId();
        if (type != QMetaType::QVariantList && type != QMetaType::QStringList) {
            return false;
        }
        QStringList paths;
        for (const QVariant &item : value.toList()) {
            if (item.typeId() != QMetaType::QString) {
                return false;
            }
            const QString path = item.toString().trimmed();
            if (path.isEmpty()) {
                return false;
            }
            if (!paths.contains(path)) {
                paths << path;
            }
        }
        result = paths;
        break;
    }
    }
    if (normalized) {
        *normalized = result;
    }
    return true;
}

QVariantMap UiSettings::load(const Database *db)
{
    QVariantMap out = defaults();
    if (!db || !db->isOpen()) {
        return out;
    }
    for (const Entry &e : entries()) {
        const QString key = QString::fromLatin1(e.key);
        bool found = false;
        const QString stored = db->setting(storageKey(key), &found);
        if (!found) {
            continue;
        }
        const QVariant value = parseStored(e.kind, stored);
        if (value.isValid()) {
            out.insert(key, value);
        }
    }
    return out;
}

bool UiSettings::save(Database *db, const QString &key, const QVariant &value)
{
    QVariant normalized;
    if (!validate(key, value, &normalized)) {
        return false;
    }
    if (!db || !db->isOpen()) {
        return false;
    }
    return db->setSetting(storageKey(key), toStored(kind(key), normalized));
}

} // namespace esheep
