#include "filesystem/FileScanner.h"

#include <QDir>
#include <QStandardPaths>
#include <QStorageInfo>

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

bool sameOrBelow(const QString &path, const QString &root)
{
    if (root.isEmpty()) {
        return false;
    }
    if (path.compare(root, pathCase()) == 0) {
        return true;
    }
    const QString prefix = root.endsWith(QLatin1Char('/')) ? root : root + QLatin1Char('/');
    return path.startsWith(prefix, pathCase());
}

struct Walk {
    const ScanOptions &options;
    ScanResult &result;

    void folder(const QString &dirPath, int depth)
    {
        if (result.truncated) {
            return;
        }
        QDir dir(dirPath);
        // No QDir::Hidden and no QDir::System: hidden and system entries are skipped.
        const QFileInfoList entries =
            dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (const QFileInfo &info : entries) {
            if (FileScanner::isLink(info)) {
                result.skipped << QStringLiteral("link: ") + info.absoluteFilePath();
                continue;
            }
            if (info.isDir()) {
                if (info.fileName().compare(QLatin1String(FileScanner::reviewFolderName), pathCase()) == 0) {
                    continue;
                }
                if (depth < options.maxDepth) {
                    folder(info.absoluteFilePath(), depth + 1);
                }
                continue;
            }
            if (!info.isFile()) {
                continue;
            }
            if (result.files.size() >= options.maxFiles) {
                result.truncated = true;
                return;
            }
            ScannedFile f;
            f.path = info.absoluteFilePath();
            f.folder = info.absolutePath();
            f.fileName = info.fileName();
            f.fileType = info.suffix().toLower();
            f.size = info.size();
            f.modified = info.lastModified(QTimeZone::UTC);
            result.files.append(f);
        }
    }
};

} // namespace

QString FileScanner::canonical(const QString &path)
{
    const QString c = QFileInfo(path).canonicalFilePath();
    return c.isEmpty() ? QString() : QDir::fromNativeSeparators(c);
}

bool FileScanner::isLink(const QFileInfo &info)
{
    return info.isSymLink() || info.isSymbolicLink() || info.isJunction() || info.isShortcut()
           || info.isAlias();
}

bool FileScanner::isInside(const QString &path, const QStringList &permittedFolders)
{
    if (path.isEmpty()) {
        return false;
    }
    const QString cleaned = QDir::cleanPath(QDir::fromNativeSeparators(QDir(path).absolutePath()));
    if (cleaned.split(QLatin1Char('/')).contains(QLatin1String(".."))) {
        return false;
    }
    // Resolve the nearest existing ancestor, then add back the missing part.
    QString existing = cleaned;
    QString rest;
    while (!existing.isEmpty() && !QFileInfo::exists(existing)) {
        const int slash = existing.lastIndexOf(QLatin1Char('/'));
        if (slash <= 0) {
            return false;
        }
        rest = existing.mid(slash) + rest;
        existing = existing.left(slash);
    }
    const QString resolvedBase = canonical(existing);
    if (resolvedBase.isEmpty()) {
        return false;
    }
    const QString resolved = resolvedBase + rest;
    for (const QString &rootIn : permittedFolders) {
        const QString root = canonical(rootIn);
        if (!sameOrBelow(resolved, root)) {
            continue;
        }
        // canonicalFilePath() does not resolve junctions on Windows, so a path
        // can look inside while really leading elsewhere. Refuse it if any
        // existing part below the permitted folder is a link.
        QString walk = root;
        bool throughLink = false;
        const QStringList parts = resolvedBase.mid(root.size()).split(QLatin1Char('/'), Qt::SkipEmptyParts);
        for (const QString &part : parts) {
            walk += QLatin1Char('/') + part;
            if (isLink(QFileInfo(walk))) {
                throughLink = true;
                break;
            }
        }
        if (!throughLink) {
            return true;
        }
    }
    return false;
}

bool FileScanner::validateWatchedFolder(const QString &path, QString *normalized, QString *reason)
{
    const auto refuse = [reason](const QString &why) {
        if (reason) {
            *reason = why;
        }
        return false;
    };
    const QFileInfo info(path);
    if (path.trimmed().isEmpty() || !info.exists()) {
        return refuse(QStringLiteral("that folder does not exist"));
    }
    if (isLink(info)) {
        return refuse(QStringLiteral("that is a link, not a real folder"));
    }
    if (!info.isDir()) {
        return refuse(QStringLiteral("that is not a folder"));
    }
    const QString c = canonical(path);
    if (c.isEmpty()) {
        return refuse(QStringLiteral("that folder cannot be read"));
    }
    if (QDir(c).isRoot() || c.compare(QDir::fromNativeSeparators(QStorageInfo(c).rootPath()), pathCase()) == 0) {
        return refuse(QStringLiteral("a whole drive is too much to watch; pick a folder"));
    }
#ifdef Q_OS_WIN
    for (const char *var : {"SystemRoot", "ProgramFiles", "ProgramFiles(x86)", "ProgramW6432", "ProgramData"}) {
        const QString sys = canonical(qEnvironmentVariable(var));
        if (!sys.isEmpty() && (sameOrBelow(c, sys) || sameOrBelow(sys, c))) {
            return refuse(QStringLiteral("system folders are off limits"));
        }
    }
#endif
    if (normalized) {
        *normalized = c;
    }
    return true;
}

ScanResult FileScanner::scan(const QStringList &permittedFolders, const ScanOptions &options)
{
    ScanResult result;
    QStringList seen;
    for (const QString &root : permittedFolders) {
        QString normalized, why;
        if (!validateWatchedFolder(root, &normalized, &why)) {
            result.skipped << QStringLiteral("folder: ") + root + QStringLiteral(" (") + why + QLatin1Char(')');
            continue;
        }
        // Skip a folder already covered by another permitted folder.
        bool covered = false;
        for (const QString &s : seen) {
            if (sameOrBelow(normalized, s)) {
                covered = true;
            }
        }
        if (covered) {
            continue;
        }
        seen << normalized;
        Walk{options, result}.folder(normalized, 0);
        if (result.truncated) {
            break;
        }
    }
    return result;
}

} // namespace esheep
