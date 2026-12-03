#include "intelligence/RuleImport.h"

#include "filesystem/FileOrganizer.h"
#include "intelligence/PreferenceEngine.h"
#include "memory/Database.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

namespace esheep {

namespace {

Qt::CaseSensitivity pathCase()
{
#ifdef Q_OS_WIN
    return Qt::CaseInsensitive;
#else
    return Qt::CaseSensitive;
#endif
}

QString joined(const QString &root, const QString &relative)
{
    return relative == QLatin1String(".") ? root : root + QLatin1Char('/') + relative;
}

bool samePath(const QString &a, const QString &b)
{
    return QDir::cleanPath(a).compare(QDir::cleanPath(b), pathCase()) == 0;
}

} // namespace

QVariantMap ImportedRule::toMap() const
{
    return {{QStringLiteral("name"), name},
            {QStringLiteral("extensions"), extensions},
            {QStringLiteral("source"), source},
            {QStringLiteral("destination"), destination}};
}

ImportedRule ImportedRule::fromMap(const QVariantMap &m)
{
    ImportedRule r;
    r.name = m.value(QStringLiteral("name")).toString();
    r.extensions = m.value(QStringLiteral("extensions")).toStringList();
    r.source = m.value(QStringLiteral("source")).toString();
    r.destination = m.value(QStringLiteral("destination")).toString();
    return r;
}

bool RuleImport::validRelativePath(const QString &pathIn, bool allowDot, QString *why)
{
    const auto bad = [why](const QString &w) {
        if (why) {
            *why = w;
        }
        return false;
    };
    const QString path = QString(pathIn).replace(QLatin1Char('\\'), QLatin1Char('/'));
    if (path.isEmpty() || path.size() > maxPathLength) {
        return bad(QStringLiteral("must be a folder name of 1 to %1 characters").arg(maxPathLength));
    }
    if (path == QLatin1String(".")) {
        return allowDot ? true : bad(QStringLiteral("cannot be the watched folder itself"));
    }
    static const QRegularExpression drive(QStringLiteral("^[A-Za-z]:"));
    if (path.startsWith(QLatin1Char('/')) || drive.match(path).hasMatch()) {
        return bad(QStringLiteral("must be relative to the watched folder, not a full path"));
    }
    static const QRegularExpression forbidden(QStringLiteral("[<>:\"|?*\\x00-\\x1f]"));
    if (forbidden.match(path).hasMatch()) {
        return bad(QStringLiteral("contains characters a folder name cannot have"));
    }
    for (const QString &part : path.split(QLatin1Char('/'))) {
        if (part.isEmpty() || part == QLatin1String(".") || part == QLatin1String("..")) {
            return bad(QStringLiteral("must not contain empty parts, \".\" or \"..\""));
        }
        if (part.endsWith(QLatin1Char(' ')) || part.endsWith(QLatin1Char('.'))) {
            return bad(QStringLiteral("folder names cannot end with a space or a dot"));
        }
        if (part.compare(QLatin1String(FileScanner::reviewFolderName), Qt::CaseInsensitive) == 0) {
            return bad(QStringLiteral("cannot use the review folder"));
        }
    }
    return true;
}

ImportCheck RuleImport::parse(const QByteArray &json)
{
    ImportCheck out;
    if (json.size() > maxBytes) {
        out.errors << QStringLiteral("The file is bigger than %1 KB.").arg(maxBytes / 1024);
        return out;
    }
    QJsonParseError perr{};
    const QJsonDocument doc = QJsonDocument::fromJson(json, &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isObject()) {
        out.errors << QStringLiteral("This is not a JSON object (%1).").arg(perr.errorString());
        return out;
    }
    const QJsonObject top = doc.object();
    static const QSet<QString> topKeys{QStringLiteral("version"), QStringLiteral("description"), QStringLiteral("rules")};
    for (const QString &key : top.keys()) {
        if (!topKeys.contains(key)) {
            out.errors << QStringLiteral("Unknown key \"%1\". Only version, description and rules are allowed.").arg(key);
        }
    }
    if (!top.value(QStringLiteral("version")).isDouble() || top.value(QStringLiteral("version")).toDouble() != 1.0) {
        out.errors << QStringLiteral("\"version\" must be 1.");
    }
    if (top.contains(QStringLiteral("description"))
        && (!top.value(QStringLiteral("description")).isString()
            || top.value(QStringLiteral("description")).toString().size() > 200)) {
        out.errors << QStringLiteral("\"description\" must be text of up to 200 characters.");
    }
    const QJsonValue rulesValue = top.value(QStringLiteral("rules"));
    if (!rulesValue.isArray() || rulesValue.toArray().isEmpty()) {
        out.errors << QStringLiteral("\"rules\" must be a list with at least one rule.");
        return out;
    }
    const QJsonArray rules = rulesValue.toArray();
    if (rules.size() > maxRules) {
        out.errors << QStringLiteral("There are %1 rules; the limit is %2.").arg(rules.size()).arg(maxRules);
        return out;
    }

    static const QSet<QString> ruleKeys{QStringLiteral("name"), QStringLiteral("extensions"), QStringLiteral("source"),
                                        QStringLiteral("destination")};
    static const QRegularExpression extPattern(QStringLiteral("^[A-Za-z0-9]{1,10}$"));
    for (int i = 0; i < rules.size(); ++i) {
        const QString at = QStringLiteral("Rule %1: ").arg(i + 1);
        if (!rules.at(i).isObject()) {
            out.errors << at + QStringLiteral("must be an object.");
            continue;
        }
        const QJsonObject o = rules.at(i).toObject();
        bool ok = true;
        for (const QString &key : o.keys()) {
            if (!ruleKeys.contains(key)) {
                out.errors << at + QStringLiteral("unknown key \"%1\" (only name, extensions, source and destination).").arg(key);
                ok = false;
            }
        }
        ImportedRule r;
        const QJsonValue name = o.value(QStringLiteral("name"));
        if (!name.isString() || name.toString().trimmed().isEmpty() || name.toString().size() > maxNameLength) {
            out.errors << at + QStringLiteral("\"name\" must be text of 1 to %1 characters.").arg(maxNameLength);
            ok = false;
        } else {
            r.name = name.toString().trimmed();
        }
        const QJsonValue exts = o.value(QStringLiteral("extensions"));
        if (!exts.isArray() || exts.toArray().isEmpty() || exts.toArray().size() > maxExtensions) {
            out.errors << at + QStringLiteral("\"extensions\" must be a list of 1 to %1 file types.").arg(maxExtensions);
            ok = false;
        } else {
            for (const QJsonValue &e : exts.toArray()) {
                QString ext = e.isString() ? e.toString().trimmed() : QString();
                if (ext.startsWith(QLatin1Char('.'))) {
                    ext.remove(0, 1);
                }
                if (!extPattern.match(ext).hasMatch()) {
                    out.errors << at + QStringLiteral("each extension must be 1 to 10 letters or digits.");
                    ok = false;
                    break;
                }
                if (!r.extensions.contains(ext.toLower())) {
                    r.extensions << ext.toLower();
                }
            }
        }
        QString why;
        const QJsonValue source = o.value(QStringLiteral("source"));
        if (!source.isString() || !validRelativePath(source.toString(), true, &why)) {
            out.errors << at + QStringLiteral("\"source\" ") + (source.isString() ? why : QStringLiteral("must be text"))
                              + QLatin1Char('.');
            ok = false;
        } else {
            r.source = QDir::cleanPath(source.toString().replace(QLatin1Char('\\'), QLatin1Char('/')));
        }
        const QJsonValue destination = o.value(QStringLiteral("destination"));
        if (!destination.isString() || !validRelativePath(destination.toString(), false, &why)) {
            out.errors << at + QStringLiteral("\"destination\" ")
                              + (destination.isString() ? why : QStringLiteral("must be text")) + QLatin1Char('.');
            ok = false;
        } else {
            r.destination = QDir::cleanPath(destination.toString().replace(QLatin1Char('\\'), QLatin1Char('/')));
        }
        if (ok && r.source.compare(r.destination, pathCase()) == 0) {
            out.errors << at + QStringLiteral("\"source\" and \"destination\" are the same folder.");
            ok = false;
        }
        if (ok) {
            out.rules << r;
        }
    }
    out.ok = out.errors.isEmpty();
    return out;
}

ImportCheck RuleImport::parseFile(const QString &path)
{
    ImportCheck out;
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile() || FileScanner::isLink(info)) {
        out.errors << QStringLiteral("That file could not be found.");
        return out;
    }
    if (info.size() > maxBytes) {
        out.errors << QStringLiteral("The file is bigger than %1 KB.").arg(maxBytes / 1024);
        return out;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        out.errors << QStringLiteral("That file could not be opened: %1.").arg(f.errorString());
        return out;
    }
    return parse(f.read(maxBytes + 1));
}

PracticeResult RuleImport::practise(const QList<ImportedRule> &rules, const QString &practiceFolder)
{
    PracticeResult out;
    const QString root = FileScanner::canonical(practiceFolder);
    if (root.isEmpty() || !QDir(root).isEmpty(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System)) {
        out.failures << QStringLiteral("The practice folder must exist and be empty.");
        return out;
    }
    Database practiceDb(QStringLiteral("esheep-practice-%1").arg(reinterpret_cast<quintptr>(&out)));
    if (!practiceDb.open(root + QStringLiteral("/practice.sqlite"))) {
        out.failures << QStringLiteral("Could not open a practice record: %1").arg(practiceDb.lastError());
        return out;
    }
    const QString play = root + QStringLiteral("/play");
    FileOrganizer organizer(&practiceDb, {play});
    for (int i = 0; i < rules.size(); ++i) {
        const ImportedRule &r = rules.at(i);
        for (const QString &ext : r.extensions) {
            ++out.tried;
            const QString sourceFolder = joined(play, r.source);
            QDir().mkpath(sourceFolder);
            const QString sample = sourceFolder + QStringLiteral("/practice sample.") + ext;
            QFile f(sample);
            if (!f.open(QIODevice::WriteOnly) || f.write("practice") < 0) {
                out.failures << QStringLiteral("Rule %1 (%2): could not make a sample file.").arg(i + 1).arg(r.name);
                continue;
            }
            f.close();
            const QString destination = joined(play, r.destination);
            const MoveOutcome o = organizer.move(sample, destination, QStringLiteral("Practice: ") + r.name,
                                                 PermissionLevel::Approve, true);
            if (!o.ok || !QFileInfo::exists(destination + QStringLiteral("/practice sample.") + ext)) {
                out.failures << QStringLiteral("Rule %1 (%2), .%3: %4").arg(i + 1).arg(r.name, ext,
                                                                              o.ok ? QStringLiteral("the file did not arrive")
                                                                                   : o.error);
            }
        }
    }
    out.ok = out.failures.isEmpty() && out.tried > 0;
    return out;
}

int RuleImport::preview(const QList<ImportedRule> &rules, const QStringList &watchedFolders,
                        const QList<ScannedFile> &files)
{
    int count = 0;
    for (const ScannedFile &f : files) {
        bool matched = false;
        for (const QString &rootIn : watchedFolders) {
            const QString root = FileScanner::canonical(rootIn);
            if (root.isEmpty()) {
                continue;
            }
            for (const ImportedRule &r : rules) {
                if (r.extensions.contains(f.fileType) && samePath(f.folder, joined(root, r.source))) {
                    matched = true;
                }
            }
        }
        count += matched ? 1 : 0;
    }
    return count;
}

int RuleImport::apply(Database *db, const QList<ImportedRule> &rules, const QStringList &watchedFolders)
{
    if (!db || !db->isOpen()) {
        return -1;
    }
    int added = 0;
    for (const QString &rootIn : watchedFolders) {
        const QString root = FileScanner::canonical(rootIn);
        if (root.isEmpty()) {
            continue;
        }
        for (const ImportedRule &r : rules) {
            for (const QString &ext : r.extensions) {
                const qint64 id = db->recordPattern(ext, joined(root, r.source), joined(root, r.destination));
                if (id < 0) {
                    return -1;
                }
                // Approving the import counts as one accepted example.
                if (!PreferenceEngine::recordOutcome(db, id, true)) {
                    return -1;
                }
                ++added;
            }
        }
    }
    return added;
}

} // namespace esheep
