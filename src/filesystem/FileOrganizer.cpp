#include "filesystem/FileOrganizer.h"

#include "filesystem/FileScanner.h"
#include "memory/Database.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStorageInfo>

namespace esheep {

namespace {

MoveOutcome allowed()
{
    MoveOutcome o;
    o.ok = true;
    return o;
}

MoveOutcome refused(const QString &why, qint64 id = -1)
{
    MoveOutcome o;
    o.error = why;
    o.actionId = id;
    return o;
}

Qt::CaseSensitivity pathCase()
{
#ifdef Q_OS_WIN
    return Qt::CaseInsensitive;
#else
    return Qt::CaseSensitive;
#endif
}

bool samePath(const QString &a, const QString &b)
{
    return QDir::cleanPath(a).compare(QDir::cleanPath(b), pathCase()) == 0;
}

// The volume a path is on; for a folder that does not exist yet, its nearest
// existing parent.
QString volumeOf(const QString &path)
{
    QString p = path;
    while (!p.isEmpty() && !QFileInfo::exists(p)) {
        const int slash = p.lastIndexOf(QLatin1Char('/'));
        if (slash <= 0) {
            return {};
        }
        p = p.left(slash);
    }
    return QStorageInfo(p).rootPath();
}

// Step 1: the source must be a real file inside a permitted folder.
QString sourceProblem(const QString &source, const QStringList &roots)
{
    const QFileInfo info(source);
    if (!info.exists()) {
        return QStringLiteral("the file is no longer there");
    }
    if (FileScanner::isLink(info)) {
        return QStringLiteral("that is a link, not a real file");
    }
    if (!info.isFile()) {
        return QStringLiteral("that is not a file");
    }
    if (!FileScanner::isInside(source, roots)) {
        return QStringLiteral("that file is outside the folders I may look after");
    }
    return {};
}

// Step 2: the destination must be inside a permitted folder, not a link, on
// the same volume.
QString destinationProblem(const QString &source, const QString &folder, const QStringList &roots)
{
    if (folder.isEmpty() || !FileScanner::isInside(folder, roots)) {
        return QStringLiteral("that destination is outside the folders I may look after");
    }
    const QFileInfo info(folder);
    if (info.exists() && (FileScanner::isLink(info) || !info.isDir())) {
        return QStringLiteral("that destination is not a real folder");
    }
    const QString a = volumeOf(source), b = volumeOf(folder);
    if (a.isEmpty() || b.isEmpty() || a.compare(b, pathCase()) != 0) {
        return QStringLiteral("I only move files within one drive, so nothing has to be copied and deleted");
    }
    return {};
}

} // namespace

FileOrganizer::FileOrganizer(Database *db, QStringList permittedFolders)
    : m_db(db)
    , m_roots(std::move(permittedFolders))
{
}

MoveOutcome FileOrganizer::checkPolicy(PermissionLevel level, bool userApproved, bool authorisedBefore) const
{
    switch (PermissionPolicy::decide(level, Action::MoveFile, authorisedBefore)) {
    case Decision::Allow:
        return allowed();
    case Decision::Ask:
        return userApproved ? allowed() : refused(QStringLiteral("this move needs your approval first"));
    case Decision::Deny:
        break;
    }
    return refused(QStringLiteral("my collar doesn't allow moving files; raise it to Approve first"));
}

QString FileOrganizer::permittedRootOf(const QString &path) const
{
    for (const QString &root : m_roots) {
        if (FileScanner::isInside(path, {root})) {
            return FileScanner::canonical(root);
        }
    }
    return {};
}

QString FileOrganizer::reviewFolderFor(const QString &path) const
{
    const QString root = permittedRootOf(path);
    return root.isEmpty() ? QString() : root + QLatin1Char('/') + QLatin1String(FileScanner::reviewFolderName);
}

QString FileOrganizer::freeName(const QString &folder, const QString &fileName)
{
    const QDir dir(folder);
    if (!dir.exists(fileName)) {
        return dir.filePath(fileName);
    }
    const QFileInfo f(fileName);
    const QString base = f.completeBaseName();
    const QString ext = f.suffix().isEmpty() ? QString() : QLatin1Char('.') + f.suffix();
    for (int n = 2; n <= 999; ++n) {
        const QString candidate = QStringLiteral("%1 (%2)%3").arg(base).arg(n).arg(ext);
        if (!dir.exists(candidate)) {
            return dir.filePath(candidate);
        }
    }
    return {};
}

MoveOutcome FileOrganizer::move(const QString &sourceIn, const QString &destinationFolderIn, const QString &summary,
                                PermissionLevel level, bool userApproved, bool authorisedBefore,
                                qint64 patternId)
{
    if (!m_db || !m_db->isOpen()) {
        return refused(QStringLiteral("I can't keep a record right now, so I won't move anything"));
    }
    const QString source = QDir::fromNativeSeparators(QFileInfo(sourceIn).absoluteFilePath());
    const QString destinationFolder = QDir::cleanPath(QDir::fromNativeSeparators(QDir(destinationFolderIn).absolutePath()));

    // 3. Permission first: nothing below runs if the policy says no.
    const MoveOutcome permitted = checkPolicy(level, userApproved, authorisedBefore);
    if (!permitted.ok) {
        return permitted;
    }
    // 1. Source.
    if (const QString p = sourceProblem(source, m_roots); !p.isEmpty()) {
        return refused(p);
    }
    // 2. Destination.
    if (const QString p = destinationProblem(source, destinationFolder, m_roots); !p.isEmpty()) {
        return refused(p);
    }
    if (samePath(QFileInfo(source).absolutePath(), destinationFolder)) {
        return refused(QStringLiteral("that file is already there"));
    }
    if (!QDir().mkpath(destinationFolder)) {
        return refused(QStringLiteral("I couldn't make the destination folder"));
    }
    // mkpath might have followed a link someone created meanwhile: check again.
    if (const QString p = destinationProblem(source, destinationFolder, m_roots); !p.isEmpty()) {
        return refused(p);
    }
    // 4. Conflicts: pick a free name; never replace.
    const QString target = freeName(destinationFolder, QFileInfo(source).fileName());
    if (target.isEmpty()) {
        return refused(QStringLiteral("there are too many files with that name there already"));
    }
    // 6 (before): record the intent, so a move is never untracked.
    const qint64 id = m_db->recordMove(summary, source, target, ActionStatus::Proposed, {}, patternId);
    if (id < 0) {
        return refused(QStringLiteral("I couldn't write it down, so I didn't move it"));
    }
    // 5. A rename fails if the target exists (it never replaces), and fails
    // without touching anything if the file is locked.
    if (!QFile::rename(source, target)) {
        m_db->setActionStatus(id, ActionStatus::Failed);
        return refused(QStringLiteral("the file is in use or couldn't be moved; I left it where it was"), id);
    }
    if (QFileInfo::exists(source) || !QFileInfo::exists(target)) {
        // Should not happen; record it rather than guess.
        m_db->setActionStatus(id, ActionStatus::Failed);
        return refused(QStringLiteral("something unexpected happened; please check the file"), id);
    }
    // 6 (after).
    m_db->setActionStatus(id, ActionStatus::Completed);
    MoveOutcome done;
    done.ok = true;
    done.actionId = id;
    done.finalPath = target;
    return done;
}

MoveOutcome FileOrganizer::moveToReview(const QString &source, PermissionLevel level, bool userApproved)
{
    const QString review = reviewFolderFor(source);
    if (review.isEmpty()) {
        return refused(QStringLiteral("that file is outside the folders I may look after"));
    }
    return move(source, review,
                QStringLiteral("Set aside a copy of %1 for review").arg(QFileInfo(source).fileName()),
                level, userApproved);
}

MoveOutcome FileOrganizer::undo(qint64 actionId, PermissionLevel level, bool userApproved)
{
    if (!m_db || !m_db->isOpen()) {
        return refused(QStringLiteral("I can't keep a record right now, so I won't move anything"));
    }
    const MoveOutcome permitted = checkPolicy(level, userApproved, false);
    if (!permitted.ok) {
        return permitted;
    }
    const std::optional<UndoMove> u = m_db->undoMove(actionId);
    if (!u) {
        return refused(QStringLiteral("that can't be undone"), actionId);
    }
    if (const QString p = sourceProblem(u->from, m_roots); !p.isEmpty()) {
        return refused(QStringLiteral("I can't undo that: ") + p, actionId);
    }
    const QString folder = QFileInfo(u->to).absolutePath();
    if (const QString p = destinationProblem(u->from, folder, m_roots); !p.isEmpty()) {
        return refused(QStringLiteral("I can't undo that: ") + p, actionId);
    }
    if (QFileInfo::exists(u->to)) {
        return refused(QStringLiteral("something else is at the original place now, so I left both alone"), actionId);
    }
    if (!QDir().mkpath(folder)) {
        return refused(QStringLiteral("I couldn't recreate the original folder"), actionId);
    }
    if (!QFile::rename(u->from, u->to)) {
        return refused(QStringLiteral("the file is in use or couldn't be moved back; I left it where it was"), actionId);
    }
    if (!m_db->markUndone(actionId)) {
        // The file is back; only the record is behind. Say so rather than hide it.
        return refused(QStringLiteral("the file is back, but I couldn't update my notes"), actionId);
    }
    MoveOutcome done;
    done.ok = true;
    done.actionId = actionId;
    done.finalPath = u->to;
    return done;
}

} // namespace esheep
