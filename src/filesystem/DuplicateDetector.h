#pragma once

#include "filesystem/FileScanner.h"

#include <QByteArray>
#include <QList>
#include <QStringList>

#include <atomic>

namespace esheep {

// Files with identical contents. files[0] is the one to keep (the oldest);
// the rest are the extra copies.
struct DuplicateGroup {
    qint64 size = 0;
    QList<ScannedFile> files;
};

// Finds identical files: same size first, then the same SHA-256 hash.
// File bytes are streamed through the hash and discarded; hashes are not kept
// after the call. This reads file contents, so callers must respect the
// "Never read file contents" setting.
class DuplicateDetector {
public:
    static constexpr qint64 chunkSize = 64 * 1024;

    // errors gets one line per file that could not be read (locked, gone,
    // permission denied); those files are left out. cancel may be null.
    static QList<DuplicateGroup> find(const QList<ScannedFile> &files, QStringList *errors = nullptr,
                                      const std::atomic_bool *cancel = nullptr);

    // SHA-256 of a file, or an empty array if it cannot be read in full.
    static QByteArray hashFile(const QString &path, QString *error = nullptr,
                               const std::atomic_bool *cancel = nullptr);
};

} // namespace esheep
