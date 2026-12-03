#pragma once

#include "filesystem/FileScanner.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

namespace esheep {

// One drive (volume) the sheep looks at.
struct DriveInfo {
    QString root;  // for example "C:/"
    QString name;  // for example "C:"
    qint64 total = 0;
    qint64 free = 0;
};

// A program set to start with Windows, from the "Run" registry keys.
// Read only: the sheep never changes these.
struct StartupEntry {
    QString name;
    QString command;
    QString scope; // "you" (HKCU) or "everyone" (HKLM)
};

// The System page and Home status, built from facts only.
struct SystemReport {
    int healthScore = -1;          // 0..100
    QVariantMap storage;           // { freeText, usedText, usedFraction }
    QVariantList storageBreakdown; // [{ label, value, tone }] by kind of file in the watched folders
    QVariantList healthNotes;      // [{ text, tone }]
    QVariantList statusRows;       // [{ label, value, tone }]
    QVariantList startupApps;      // [{ name, command, scope }]
    bool lowSpace = false;
};

// Looks at storage, what fills the watched folders, and startup programs.
// It reads file sizes and names only (from the scanner), never contents, and
// changes nothing.
class SystemMonitor {
public:
    // The drives holding the watched folders; with none, the system drive.
    static QList<DriveInfo> drivesFor(const QStringList &watchedFolders);

    // Programs in HKCU and HKLM ...\CurrentVersion\Run. Empty off Windows.
    static QList<StartupEntry> startupEntries();

    // "Pictures", "Documents", "Music", "Videos", "Archives", "Programs" or "Other".
    static QString category(const QString &fileType);

    // Free space below 10% is low and below 20% is getting low.
    static constexpr double lowFreeFraction = 0.10;
    static constexpr double tightFreeFraction = 0.20;
    static constexpr int manyStartupApps = 8;

    // flagged: how many security warnings are showing.
    static SystemReport build(const QList<DriveInfo> &drives, const QList<ScannedFile> &files,
                              const QList<StartupEntry> &startup, int watchedCount, int flagged);

    static QString sizeText(qint64 bytes);
};

} // namespace esheep
