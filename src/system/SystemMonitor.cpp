#include "system/SystemMonitor.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QLocale>
#include <QSet>
#include <QSettings>
#include <QStorageInfo>

#include <algorithm>

namespace esheep {

namespace {
QString plural(qsizetype n) { return n == 1 ? QString() : QStringLiteral("s"); }
} // namespace

QString SystemMonitor::sizeText(qint64 bytes)
{
    static const QLocale english(QLocale::English, QLocale::UnitedKingdom);
    return english.formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
}

QList<DriveInfo> SystemMonitor::drivesFor(const QStringList &watchedFolders)
{
    QList<DriveInfo> out;
    QSet<QString> seen;
    QList<QStorageInfo> volumes;
    for (const QString &f : watchedFolders) {
        const QStorageInfo s(f);
        if (s.isValid() && s.isReady()) {
            volumes << s;
        }
    }
    if (volumes.isEmpty()) {
        volumes << QStorageInfo::root();
    }
    for (const QStorageInfo &s : volumes) {
        const QString root = QDir::fromNativeSeparators(s.rootPath());
        if (!s.isValid() || seen.contains(root.toLower())) {
            continue;
        }
        seen.insert(root.toLower());
        DriveInfo d;
        d.root = root;
        d.name = root.endsWith(QLatin1Char('/')) && root.size() > 1 ? root.left(root.size() - 1) : root;
        d.total = s.bytesTotal();
        d.free = s.bytesAvailable();
        out << d;
    }
    return out;
}

QList<StartupEntry> SystemMonitor::startupEntries()
{
    QList<StartupEntry> out;
#ifdef Q_OS_WIN
    const struct {
        const char *key;
        const char *scope;
    } keys[] = {
        {"HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run", "you"},
        {"HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\Run", "everyone"},
    };
    for (const auto &k : keys) {
        const QSettings run(QString::fromLatin1(k.key), QSettings::NativeFormat);
        QStringList names = run.childKeys();
        names.sort(Qt::CaseInsensitive);
        for (const QString &name : names) {
            StartupEntry e;
            e.name = name;
            e.command = run.value(name).toString();
            e.scope = QString::fromLatin1(k.scope);
            out << e;
        }
    }
#endif
    return out;
}

QString SystemMonitor::category(const QString &typeIn)
{
    static const QHash<QString, QString> map = [] {
        QHash<QString, QString> m;
        const auto add = [&m](const char *cat, std::initializer_list<const char *> exts) {
            for (const char *e : exts) {
                m.insert(QString::fromLatin1(e), QString::fromLatin1(cat));
            }
        };
        add("Pictures", {"jpg", "jpeg", "png", "gif", "bmp", "webp", "heic", "tif", "tiff", "svg", "raw"});
        add("Documents", {"pdf", "doc", "docx", "xls", "xlsx", "ppt", "pptx", "txt", "md", "rtf", "odt", "csv"});
        add("Music", {"mp3", "wav", "flac", "ogg", "m4a", "aac", "wma"});
        add("Videos", {"mp4", "mkv", "mov", "avi", "wmv", "webm"});
        add("Archives", {"zip", "rar", "7z", "tar", "gz", "iso"});
        add("Programs", {"exe", "msi", "bat", "cmd", "ps1", "jar", "appx", "msix"});
        return m;
    }();
    return map.value(typeIn.toLower(), QStringLiteral("Other"));
}

SystemReport SystemMonitor::build(const QList<DriveInfo> &drives, const QList<ScannedFile> &files,
                                  const QList<StartupEntry> &startup, int watchedCount, int flagged)
{
    SystemReport r;
    int score = 100;

    // ---- storage: the drive with the least free room ----
    const DriveInfo *worst = nullptr;
    for (const DriveInfo &d : drives) {
        if (d.total <= 0) {
            continue;
        }
        if (!worst || double(d.free) / d.total < double(worst->free) / worst->total) {
            worst = &d;
        }
    }
    if (worst) {
        const double freeFraction = double(worst->free) / double(worst->total);
        r.storage = QVariantMap{
            {QStringLiteral("freeText"), QStringLiteral("%1 free on %2").arg(sizeText(worst->free), worst->name)},
            {QStringLiteral("usedText"),
             QStringLiteral("%1 used of %2").arg(sizeText(worst->total - worst->free), sizeText(worst->total))},
            {QStringLiteral("usedFraction"), std::clamp(1.0 - freeFraction, 0.0, 1.0)},
        };
        const int percent = int(freeFraction * 100.0 + 0.5);
        if (freeFraction < lowFreeFraction) {
            score -= 35;
            r.lowSpace = true;
            r.healthNotes << QVariantMap{{QStringLiteral("text"),
                                          QStringLiteral("%1 is nearly full: only %2% free.").arg(worst->name).arg(percent)},
                                         {QStringLiteral("tone"), QStringLiteral("rose")}};
        } else if (freeFraction < tightFreeFraction) {
            score -= 15;
            r.healthNotes << QVariantMap{{QStringLiteral("text"),
                                          QStringLiteral("%1 is getting full: %2% free.").arg(worst->name).arg(percent)},
                                         {QStringLiteral("tone"), QStringLiteral("wheat")}};
        } else {
            r.healthNotes << QVariantMap{{QStringLiteral("text"),
                                          QStringLiteral("%1 has plenty of room: %2% free.").arg(worst->name).arg(percent)},
                                         {QStringLiteral("tone"), QStringLiteral("pasture")}};
        }
        r.statusRows << QVariantMap{{QStringLiteral("label"), QStringLiteral("Free space")},
                                    {QStringLiteral("value"), QStringLiteral("%1 on %2").arg(sizeText(worst->free), worst->name)},
                                    {QStringLiteral("tone"), r.lowSpace ? QStringLiteral("rose")
                                                             : freeFraction < tightFreeFraction ? QStringLiteral("wheat")
                                                                                                : QStringLiteral("pasture")}};
    }

    // ---- what fills the watched folders ----
    struct Bucket {
        qint64 bytes = 0;
        int count = 0;
    };
    QHash<QString, Bucket> buckets;
    for (const ScannedFile &f : files) {
        Bucket &b = buckets[category(f.fileType)];
        b.bytes += f.size;
        ++b.count;
    }
    QStringList cats = buckets.keys();
    std::sort(cats.begin(), cats.end(),
              [&](const QString &a, const QString &b) { return buckets[a].bytes > buckets[b].bytes; });
    static const QStringList tones{QStringLiteral("pasture"), QStringLiteral("wheat"), QStringLiteral("slate"),
                                   QStringLiteral("rose"), QStringLiteral("inkSoft")};
    for (int i = 0; i < cats.size(); ++i) {
        const Bucket &b = buckets[cats[i]];
        r.storageBreakdown << QVariantMap{
            {QStringLiteral("label"), QStringLiteral("%1 (%2 file%3)").arg(cats[i]).arg(b.count).arg(plural(b.count))},
            {QStringLiteral("value"), sizeText(b.bytes)},
            {QStringLiteral("tone"), tones.at(std::min(i, int(tones.size()) - 1))},
        };
    }

    // ---- the biggest files ----
    QList<ScannedFile> big = files;
    std::sort(big.begin(), big.end(), [](const ScannedFile &a, const ScannedFile &b) { return a.size > b.size; });
    for (int i = 0; i < big.size() && i < 3; ++i) {
        if (big[i].size < 100LL * 1024 * 1024) {
            break; // only mention files of 100 MB or more
        }
        r.healthNotes << QVariantMap{
            {QStringLiteral("text"), QStringLiteral("Big file: %1 (%2) in %3")
                                         .arg(big[i].fileName, sizeText(big[i].size), QDir(big[i].folder).dirName())},
            {QStringLiteral("tone"), QStringLiteral("wheat")}};
    }

    // ---- startup programs ----
    QVariantList startupList;
    QStringList names;
    for (const StartupEntry &e : startup) {
        startupList << QVariantMap{{QStringLiteral("name"), e.name},
                                   {QStringLiteral("command"), e.command},
                                   {QStringLiteral("scope"), e.scope}};
        names << e.name;
    }
    r.startupApps = startupList;
    if (startup.size() > manyStartupApps) {
        score -= 10;
    }
    if (!startup.isEmpty()) {
        const QString shown = names.mid(0, 4).join(QStringLiteral(", "))
                              + (names.size() > 4 ? QStringLiteral(" and %1 more").arg(names.size() - 4) : QString());
        r.healthNotes << QVariantMap{
            {QStringLiteral("text"), QStringLiteral("%1 program%2 set to start with Windows: %3.")
                                         .arg(startup.size()).arg(plural(startup.size()), shown)},
            {QStringLiteral("tone"), startup.size() > manyStartupApps ? QStringLiteral("wheat") : QStringLiteral("slate")}};
    }
    r.statusRows << QVariantMap{{QStringLiteral("label"), QStringLiteral("Starts with Windows")},
                                {QStringLiteral("value"), QStringLiteral("%1 program%2").arg(startup.size()).arg(plural(startup.size()))},
                                {QStringLiteral("tone"), startup.size() > manyStartupApps ? QStringLiteral("wheat")
                                                                                          : QStringLiteral("slate")}};

    // ---- security, as a count ----
    score -= std::min(20, flagged * 5);
    r.statusRows << QVariantMap{{QStringLiteral("label"), QStringLiteral("Caught my eye")},
                                {QStringLiteral("value"), flagged == 0 ? QStringLiteral("nothing") : QString::number(flagged)},
                                {QStringLiteral("tone"), flagged == 0 ? QStringLiteral("pasture") : QStringLiteral("rose")}};
    r.statusRows << QVariantMap{{QStringLiteral("label"), QStringLiteral("Watching")},
                                {QStringLiteral("value"), watchedCount == 0 ? QStringLiteral("no folders yet")
                                                          : QStringLiteral("%1 folder%2, %3 file%4")
                                                                .arg(watchedCount).arg(plural(watchedCount))
                                                                .arg(files.size()).arg(plural(files.size()))},
                                {QStringLiteral("tone"), watchedCount == 0 ? QStringLiteral("inkSoft") : QStringLiteral("slate")}};

    r.healthScore = std::clamp(score, 0, 100);
    return r;
}

} // namespace esheep
