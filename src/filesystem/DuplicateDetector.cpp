#include "filesystem/DuplicateDetector.h"

#include <QCryptographicHash>
#include <QFile>
#include <QHash>
#include <QMap>

#include <algorithm>

namespace esheep {

QByteArray DuplicateDetector::hashFile(const QString &path, QString *error, const std::atomic_bool *cancel)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = file.errorString();
        }
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    QByteArray buffer;
    while (!file.atEnd()) {
        if (cancel && cancel->load()) {
            if (error) {
                *error = QStringLiteral("cancelled");
            }
            return {};
        }
        buffer = file.read(chunkSize);
        if (buffer.isEmpty() && file.error() != QFileDevice::NoError) {
            if (error) {
                *error = file.errorString();
            }
            return {};
        }
        hash.addData(buffer);
    }
    return hash.result();
}

QList<DuplicateGroup> DuplicateDetector::find(const QList<ScannedFile> &files, QStringList *errors,
                                              const std::atomic_bool *cancel)
{
    // 1. Group by size. Empty files are all "identical" and never interesting.
    QMap<qint64, QList<ScannedFile>> bySize;
    for (const ScannedFile &f : files) {
        if (f.size > 0) {
            bySize[f.size].append(f);
        }
    }

    // 2. Within each size, group by hash.
    QList<DuplicateGroup> out;
    for (auto it = bySize.cbegin(); it != bySize.cend(); ++it) {
        if (it.value().size() < 2) {
            continue;
        }
        QHash<QByteArray, QList<ScannedFile>> byHash;
        for (const ScannedFile &f : it.value()) {
            if (cancel && cancel->load()) {
                return out;
            }
            QString error;
            const QByteArray h = hashFile(f.path, &error, cancel);
            if (h.isEmpty()) {
                if (errors) {
                    *errors << f.path + QStringLiteral(": ") + error;
                }
                continue;
            }
            byHash[h].append(f);
        }
        for (auto group = byHash.begin(); group != byHash.end(); ++group) {
            if (group.value().size() < 2) {
                continue;
            }
            QList<ScannedFile> list = group.value();
            // Keep the oldest; ties broken by path so the order is stable.
            std::sort(list.begin(), list.end(), [](const ScannedFile &a, const ScannedFile &b) {
                return a.modified != b.modified ? a.modified < b.modified : a.path < b.path;
            });
            out.append(DuplicateGroup{it.key(), list});
        }
    }
    // Biggest savings first.
    std::sort(out.begin(), out.end(), [](const DuplicateGroup &a, const DuplicateGroup &b) {
        return a.size * (a.files.size() - 1) > b.size * (b.files.size() - 1);
    });
    return out;
}

} // namespace esheep
