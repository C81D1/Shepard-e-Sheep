#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <memory>

namespace esheep {

class Database;

// Runs file work on its own thread: scanning, hashing, moving, undoing and
// checking imported rules. It opens its own connection to the database file,
// because a Qt SQL connection may only be used on the thread that opened it.
//
// Call the slots through queued connections (QMetaObject::invokeMethod with
// Qt::QueuedConnection). Results come back as plain maps and lists, so no
// types need registering.
class FileWorker : public QObject
{
    Q_OBJECT

public:
    explicit FileWorker(const QString &databasePath, QObject *parent = nullptr);
    ~FileWorker() override;

public slots:
    // Scans the folders and asks the DecisionEngine about each learned
    // pattern: Observe patterns are skipped, Ask patterns become "Ready to
    // tidy" groups, and Act patterns (score >= 0.9, 10+ examples, Automate,
    // automation granted) are moved straight away and can be undone.
    // hashDuplicates: look for identical files (reads file contents).
    // level: the PermissionLevel, as an int.
    void scan(const QStringList &folders, bool hashDuplicates, int level);

    // moves: [{ source, destinationFolder, summary, review, patternId, learn }].
    // review true means "into the review folder" and destinationFolder is
    // ignored. The user asked for these moves (they clicked), so Ask counts
    // as approved. Each pattern with at least one successful move gets one
    // accepted verdict. learn true (and no patternId): after a successful
    // move, record the pattern (type, source folder, destination folder) with
    // this move as its first accept, and link the move to it.
    void moveFiles(const QStringList &folders, const QVariantList &moves, int level);

    // Undoing a move a pattern suggested counts as one rejected verdict.
    void undo(const QStringList &folders, qint64 actionId, int level);

    // Validates an imported rules file, practises the rules in an empty
    // temporary folder and counts the watched files they would move. Moves
    // no user file.
    void checkImport(const QStringList &folders, const QString &path);

signals:
    // { files, toTidy, duplicates, skipped, unreadable, truncated, hashed,
    //   autoMoved, autoErrors: [string], looseFiles }
    void scanFinished(const QVariantMap &result);
    // { moved, failed, errors: [string], learned, learnedTypes: [string] }
    void movesFinished(const QVariantMap &result);
    // { ok, error }
    void undoFinished(const QVariantMap &result);
    // { ok, errors: [string], rules: [map], practised, matches }
    void importChecked(const QVariantMap &result);

private:
    Database *database();

    QString m_path;
    std::unique_ptr<Database> m_db;
};

} // namespace esheep
