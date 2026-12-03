#pragma once

#include "filesystem/FileScanner.h"

#include <QList>
#include <QSet>
#include <QString>

namespace esheep {

// A file that caught the sheep's eye. A warning, not a verdict: eSheep is
// not antivirus software (docs/SECURITY.md section 5).
struct SecurityFlag {
    QString path;
    QString name;
    QString reason;   // short headline
    QString detail;   // why, in plain words
    QString severity; // "rose" (likely a trick) or "wheat" (worth a look)
    QString key;      // identifies this warning for "Leave it"
};

// Checks the scanner's file list using names, folders and Windows' own
// download mark only. It never opens or runs a file's contents and never
// changes anything.
//
//   - a document or picture name hiding a program, for example
//     "invoice.pdf.exe", or a name using the right-to-left trick;
//   - a program or script in a Downloads folder;
//   - a program or script Windows marked as downloaded from the internet
//     (the Zone.Identifier stream, zone 3 or 4).
class SecurityMonitor {
public:
    static bool isRunnable(const QString &fileType);

    // dismissed: keys the user answered "Leave it" to.
    static QList<SecurityFlag> check(const QList<ScannedFile> &files, const QSet<QString> &dismissed = {});

    // True if Windows marked the file as coming from the internet. Reads the
    // small "Zone.Identifier" stream Windows attaches, not the file itself.
    static bool fromInternet(const QString &path);
};

} // namespace esheep
