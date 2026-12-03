#include "security/SecurityMonitor.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

namespace esheep {

namespace {

const QSet<QString> &runnableTypes()
{
    static const QSet<QString> s{
        QStringLiteral("exe"), QStringLiteral("scr"), QStringLiteral("com"), QStringLiteral("pif"),
        QStringLiteral("bat"), QStringLiteral("cmd"), QStringLiteral("js"),  QStringLiteral("jse"),
        QStringLiteral("vbs"), QStringLiteral("vbe"), QStringLiteral("wsf"), QStringLiteral("hta"),
        QStringLiteral("ps1"), QStringLiteral("msi"), QStringLiteral("jar"), QStringLiteral("cpl"),
        QStringLiteral("reg"),
    };
    return s;
}

const QSet<QString> &disguiseTypes()
{
    static const QSet<QString> s{
        QStringLiteral("pdf"), QStringLiteral("doc"), QStringLiteral("docx"), QStringLiteral("xls"),
        QStringLiteral("xlsx"), QStringLiteral("ppt"), QStringLiteral("pptx"), QStringLiteral("txt"),
        QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"), QStringLiteral("gif"),
        QStringLiteral("mp3"), QStringLiteral("mp4"), QStringLiteral("zip"), QStringLiteral("rtf"),
        QStringLiteral("csv"),
    };
    return s;
}

bool inDownloads(const QString &folder)
{
    for (const QString &part : QDir::fromNativeSeparators(folder).split(QLatin1Char('/'))) {
        if (part.compare(QLatin1String("Downloads"), Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

SecurityFlag make(const ScannedFile &f, const QString &kind, const QString &reason, const QString &detail,
                  const QString &severity)
{
    return SecurityFlag{f.path, f.fileName, reason, detail, severity, f.path + QLatin1Char('|') + kind};
}

} // namespace

bool SecurityMonitor::isRunnable(const QString &fileType)
{
    return runnableTypes().contains(fileType.toLower());
}

bool SecurityMonitor::fromInternet(const QString &path)
{
#ifdef Q_OS_WIN
    QFile zone(QDir::toNativeSeparators(path) + QStringLiteral(":Zone.Identifier"));
    if (!zone.open(QIODevice::ReadOnly)) {
        return false;
    }
    static const QRegularExpression id(QStringLiteral("ZoneId\\s*=\\s*([0-9])"));
    const auto m = id.match(QString::fromLatin1(zone.read(4096)));
    return m.hasMatch() && m.captured(1).toInt() >= 3;
#else
    Q_UNUSED(path);
    return false;
#endif
}

QList<SecurityFlag> SecurityMonitor::check(const QList<ScannedFile> &files, const QSet<QString> &dismissed)
{
    QList<SecurityFlag> out;
    const auto add = [&](const SecurityFlag &flag) {
        if (!dismissed.contains(flag.key)) {
            out << flag;
        }
    };
    for (const ScannedFile &f : files) {
        const QString type = f.fileType.toLower();
        const bool runnable = isRunnable(type);

        // Right-to-left override: makes "photo\u202Egpj.exe" display as "photoexe.jpg".
        if (f.fileName.contains(QChar(0x202E))) {
            add(make(f, QStringLiteral("rtlo"), QStringLiteral("Its name is written backwards in places"),
                     QStringLiteral("The name uses a hidden character that reverses text, a trick to make a "
                                    "program look like something else."),
                     QStringLiteral("rose")));
            continue;
        }
        if (runnable) {
            // "invoice.pdf.exe", "photo.jpg   .scr"
            const QString base = QFileInfo(f.fileName).completeBaseName();
            const QString inner = QFileInfo(base.trimmed()).suffix().toLower();
            if (!inner.isEmpty() && disguiseTypes().contains(inner)) {
                add(make(f, QStringLiteral("double"),
                         QStringLiteral("A .%1 that is really a .%2").arg(inner, type),
                         QStringLiteral("It's named like a .%1, but it's a program. That's a common trick; "
                                        "don't open it unless you know where it came from.").arg(inner),
                         QStringLiteral("rose")));
                continue;
            }
            const bool downloads = inDownloads(f.folder);
            const bool internet = fromInternet(f.path);
            if (downloads || internet) {
                add(make(f, QStringLiteral("program"),
                         internet ? QStringLiteral("A program from the internet")
                                  : QStringLiteral("A program in Downloads"),
                         QStringLiteral("A .%1 file can run on your computer%2. Fine if you meant to download it.")
                             .arg(type, internet ? QStringLiteral(", and Windows says it was downloaded") : QString()),
                         QStringLiteral("wheat")));
            }
        }
    }
    return out;
}

} // namespace esheep
