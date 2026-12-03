#include "core/Handoff.h"

#include "intelligence/DecisionEngine.h"
#include "intelligence/PreferenceEngine.h"
#include "memory/Database.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>

namespace esheep {

namespace {

// Keeps one line of Markdown on one line and stops stray formatting.
QString clean(QString s)
{
    s.replace(QLatin1Char('\r'), QLatin1Char(' ')).replace(QLatin1Char('\n'), QLatin1Char(' '));
    s.replace(QLatin1Char('`'), QLatin1Char('\''));
    return s.trimmed();
}

QString valueText(const QVariant &v, const QString &home)
{
    if (v.typeId() == QMetaType::QStringList || v.typeId() == QMetaType::QVariantList) {
        QStringList parts;
        for (const QString &s : v.toStringList()) {
            parts << Handoff::tidyPath(s, home);
        }
        return parts.isEmpty() ? QStringLiteral("(none)") : parts.join(QStringLiteral(", "));
    }
    if (v.typeId() == QMetaType::Bool) {
        return v.toBool() ? QStringLiteral("on") : QStringLiteral("off");
    }
    return Handoff::tidyPath(v.toString(), home);
}

} // namespace

bool Handoff::looksSecret(const QString &key)
{
    static const QRegularExpression secret(QStringLiteral("key|token|secret|password|passwd|credential"),
                                           QRegularExpression::CaseInsensitiveOption);
    return secret.match(key).hasMatch();
}

QString Handoff::tidyPath(const QString &pathIn, const QString &homeIn)
{
    const QString path = QDir::fromNativeSeparators(pathIn);
    const QString home = QDir::fromNativeSeparators(homeIn);
    if (home.isEmpty()) {
        return path;
    }
#ifdef Q_OS_WIN
    const Qt::CaseSensitivity cs = Qt::CaseInsensitive;
#else
    const Qt::CaseSensitivity cs = Qt::CaseSensitive;
#endif
    if (path.compare(home, cs) == 0) {
        return QStringLiteral("~");
    }
    if (path.startsWith(home + QLatin1Char('/'), cs)) {
        return QStringLiteral("~") + path.mid(home.size());
    }
    // Also hide the home folder where it appears inside a note.
    QString out = path;
    out.replace(home + QLatin1Char('/'), QStringLiteral("~/"), cs);
    return out;
}

QString Handoff::build(const Database *db, PermissionLevel level, const QVariantMap &settings,
                       const QString &homeIn, const QDateTime &nowIn)
{
    const QString home = homeIn.isEmpty() ? QDir::homePath() : homeIn;
    const QDateTime now = nowIn.isValid() ? nowIn : QDateTime::currentDateTimeUtc();
    const bool open = db && db->isOpen();
    QStringList md;

    md << QStringLiteral("# eSheep handoff for Kiro") << QString();
    md << QStringLiteral("Written %1 UTC. Built from eSheep's own records only: no file contents, no secrets.")
              .arg(now.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm")))
       << QString();

    md << QStringLiteral("## State") << QString();
    md << QStringLiteral("- Schema version: %1").arg(open ? db->storedSchemaVersion() : -1);
    md << QStringLiteral("- Permission level: %1").arg(PermissionPolicy::toString(level));
    md << QStringLiteral("- Database: %1").arg(open ? QStringLiteral("open") : QStringLiteral("not available"));
    md << QString();

    md << QStringLiteral("## Watched folders") << QString();
    const QStringList watched = settings.value(QStringLiteral("watched_folders")).toStringList();
    if (watched.isEmpty()) {
        md << QStringLiteral("- (none)");
    }
    for (const QString &f : watched) {
        md << QStringLiteral("- %1").arg(clean(tidyPath(f, home)));
    }
    md << QString();

    md << QStringLiteral("## Learned patterns") << QString();
    const QList<FilePattern> patterns = open ? db->patterns() : QList<FilePattern>{};
    if (patterns.isEmpty()) {
        md << QStringLiteral("- (none)");
    }
    for (const FilePattern &p : patterns) {
        const double s = PreferenceEngine::score(p.accepts, p.total);
        const bool granted = db->isAuthorised(Action::MoveFile, QStringLiteral("pattern:%1").arg(p.id));
        md << QStringLiteral("- #%1 .%2 from %3 to %4: score %5 (%6 of %7 accepted), seen %8 times, verdict %9%10")
                  .arg(p.id)
                  .arg(clean(p.fileType), clean(tidyPath(p.sourceFolder, home)), clean(tidyPath(p.destinationFolder, home)))
                  .arg(s, 0, 'f', 2)
                  .arg(p.accepts)
                  .arg(p.total)
                  .arg(p.occurrences)
                  .arg(QLatin1String(DecisionEngine::name(DecisionEngine::decide(s, p.total, level, granted))),
                       granted ? QStringLiteral(", automation allowed") : QString());
    }
    md << QString();

    md << QStringLiteral("## Gap log (what I could not handle)") << QString();
    const QList<GapEntry> gaps = open ? db->gaps(50) : QList<GapEntry>{};
    if (gaps.isEmpty()) {
        md << QStringLiteral("- (none)");
    }
    for (const GapEntry &g : gaps) {
        md << QStringLiteral("- %1: %2 (%3 times, last %4)")
                  .arg(clean(g.kind), clean(tidyPath(g.detail, home)))
                  .arg(g.count)
                  .arg(g.lastSeen.toUTC().toString(QStringLiteral("yyyy-MM-dd")));
    }
    md << QString();

    md << QStringLiteral("## Recent corrections") << QString();
    int corrections = 0;
    if (open) {
        for (const BehaviourEvent &e : db->events(200)) {
            if (e.kind != QLatin1String("correction") || corrections >= 20) {
                continue;
            }
            ++corrections;
            md << QStringLiteral("- %1 .%2 from %3 to %4 was not right")
                      .arg(e.occurredAt.toUTC().toString(QStringLiteral("yyyy-MM-dd")), clean(e.fileType),
                           clean(tidyPath(e.sourceFolder, home)), clean(tidyPath(e.destinationFolder, home)));
        }
    }
    if (corrections == 0) {
        md << QStringLiteral("- (none)");
    }
    md << QString();

    md << QStringLiteral("## Settings") << QString();
    QStringList keys = settings.keys();
    keys.sort();
    for (const QString &k : keys) {
        if (k == QLatin1String("watched_folders")) {
            continue; // listed above
        }
        md << QStringLiteral("- %1: %2").arg(clean(k), looksSecret(k) ? QStringLiteral("(redacted)")
                                                                     : clean(valueText(settings.value(k), home)));
    }
    md << QString();
    return md.join(QLatin1Char('\n'));
}

QString Handoff::buildJson(const Database *db, PermissionLevel level, const QVariantMap &settings,
                           const QString &homeIn, const QDateTime &nowIn)
{
    const QString home = homeIn.isEmpty() ? QDir::homePath() : homeIn;
    const QDateTime now = nowIn.isValid() ? nowIn : QDateTime::currentDateTimeUtc();
    const bool open = db && db->isOpen();
    const auto day = [](const QDateTime &t) { return t.toUTC().toString(QStringLiteral("yyyy-MM-dd")); };

    QJsonObject root;
    root.insert(QStringLiteral("format_version"), jsonFormatVersion);
    root.insert(QStringLiteral("generated_utc"), now.toUTC().toString(QStringLiteral("yyyy-MM-dd'T'HH:mm:ss'Z'")));
    root.insert(QStringLiteral("schema_version"), open ? db->storedSchemaVersion() : -1);
    root.insert(QStringLiteral("permission_level"), PermissionPolicy::toString(level));
    root.insert(QStringLiteral("database_available"), open);

    QJsonArray watched;
    for (const QString &f : settings.value(QStringLiteral("watched_folders")).toStringList()) {
        watched.append(tidyPath(f, home));
    }
    root.insert(QStringLiteral("watched_folders"), watched);

    QJsonArray patterns;
    for (const FilePattern &p : open ? db->patterns() : QList<FilePattern>{}) {
        const double s = PreferenceEngine::score(p.accepts, p.total);
        const bool granted = db->isAuthorised(Action::MoveFile, QStringLiteral("pattern:%1").arg(p.id));
        QJsonObject o;
        o.insert(QStringLiteral("id"), static_cast<double>(p.id));
        o.insert(QStringLiteral("file_type"), p.fileType);
        o.insert(QStringLiteral("source_folder"), tidyPath(p.sourceFolder, home));
        o.insert(QStringLiteral("destination_folder"), tidyPath(p.destinationFolder, home));
        o.insert(QStringLiteral("score"), qRound(s * 100.0) / 100.0);
        o.insert(QStringLiteral("accepts"), p.accepts);
        o.insert(QStringLiteral("verdicts"), p.total);
        o.insert(QStringLiteral("occurrences"), p.occurrences);
        o.insert(QStringLiteral("confirmed"), p.confirmed);
        o.insert(QStringLiteral("verdict"),
                 QString::fromLatin1(DecisionEngine::name(DecisionEngine::decide(s, p.total, level, granted))));
        o.insert(QStringLiteral("automation_allowed"), granted);
        patterns.append(o);
    }
    root.insert(QStringLiteral("patterns"), patterns);

    QJsonArray gaps;
    for (const GapEntry &g : open ? db->gaps(50) : QList<GapEntry>{}) {
        QJsonObject o;
        o.insert(QStringLiteral("kind"), g.kind);
        o.insert(QStringLiteral("detail"), tidyPath(g.detail, home));
        o.insert(QStringLiteral("count"), g.count);
        o.insert(QStringLiteral("last_seen"), day(g.lastSeen));
        gaps.append(o);
    }
    root.insert(QStringLiteral("gaps"), gaps);

    QJsonArray corrections;
    if (open) {
        for (const BehaviourEvent &e : db->events(200)) {
            if (e.kind != QLatin1String("correction") || corrections.size() >= 20) {
                continue;
            }
            QJsonObject o;
            o.insert(QStringLiteral("date"), day(e.occurredAt));
            o.insert(QStringLiteral("file_type"), e.fileType);
            o.insert(QStringLiteral("source_folder"), tidyPath(e.sourceFolder, home));
            o.insert(QStringLiteral("destination_folder"), tidyPath(e.destinationFolder, home));
            corrections.append(o);
        }
    }
    root.insert(QStringLiteral("corrections"), corrections);

    QJsonObject out;
    QStringList keys = settings.keys();
    keys.sort();
    for (const QString &k : keys) {
        if (k == QLatin1String("watched_folders")) {
            continue; // listed above
        }
        const QVariant v = settings.value(k);
        if (looksSecret(k)) {
            out.insert(k, QStringLiteral("(redacted)"));
        } else if (v.typeId() == QMetaType::Bool) {
            out.insert(k, v.toBool());
        } else if (v.typeId() == QMetaType::Int) {
            out.insert(k, v.toInt());
        } else if (v.typeId() == QMetaType::QStringList || v.typeId() == QMetaType::QVariantList) {
            QJsonArray a;
            for (const QString &s : v.toStringList()) {
                a.append(tidyPath(s, home));
            }
            out.insert(k, a);
        } else {
            out.insert(k, tidyPath(v.toString(), home));
        }
    }
    root.insert(QStringLiteral("settings"), out);

    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

} // namespace esheep
