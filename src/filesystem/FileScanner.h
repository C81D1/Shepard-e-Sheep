#pragma once

#include <QDateTime>
#include <QFileInfo>
#include <QList>
#include <QString>
#include <QStringList>

namespace esheep {

// One regular file found in a permitted folder. Metadata only: the scanner
// never opens files.
struct ScannedFile {
    QString path;      // absolute, canonical, '/' separators
    QString folder;    // the folder that holds it
    QString fileName;
    QString fileType;  // lower-case suffix, for example "pdf"; empty if none
    qint64 size = 0;
    QDateTime modified;
};

struct ScanOptions {
    int maxDepth = 8;       // folders below each permitted folder
    int maxFiles = 20000;   // stop after this many files in total
};

struct ScanResult {
    QList<ScannedFile> files;
    QStringList skipped;    // short reasons, for example "link: C:/x/y"
    bool truncated = false; // stopped at maxFiles
};

// Lists files in permitted folders without following links (SECURITY.md §4,
// §6). Every path it returns is inside one of the permitted folders.
class FileScanner {
public:
    // Name of the folder, inside each watched folder, that holds files set
    // aside for review. The scanner never lists it.
    static constexpr const char *reviewFolderName = "eSheep Review";

    static ScanResult scan(const QStringList &permittedFolders, const ScanOptions &options = {});

    // True for symbolic links, junctions and .lnk shortcuts.
    static bool isLink(const QFileInfo &info);

    // True if path, once resolved, is inside one of the permitted folders
    // (or is one of them). path need not exist: its nearest existing parent is
    // resolved. Paths containing ".." after cleaning are refused.
    static bool isInside(const QString &path, const QStringList &permittedFolders);

    // Checks a folder before it becomes a watched folder: it must exist, be a
    // real folder (not a link), and not be a drive root, the Windows folder or
    // a Program Files folder. *normalized gets the canonical path.
    static bool validateWatchedFolder(const QString &path, QString *normalized, QString *reason);

    // Canonical path with '/' separators, or empty if it does not exist.
    static QString canonical(const QString &path);
};

} // namespace esheep
