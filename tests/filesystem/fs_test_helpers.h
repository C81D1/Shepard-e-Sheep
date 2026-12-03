#pragma once
// Helpers for the filesystem tests: files, links and locks inside a test's
// own temporary folder. Nothing here touches anything outside that folder.

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QString>

#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace fstest {

inline QString write(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(bytes);
        f.close();
    }
    return QDir::fromNativeSeparators(QFileInfo(path).absoluteFilePath());
}

inline QByteArray read(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// Every regular file under root (links not followed), for "nothing was
// deleted" checks.
inline int countFiles(const QString &root)
{
    int n = 0;
    QDirIterator it(root, QDir::Files | QDir::Hidden | QDir::System | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        ++n;
    }
    return n;
}

// Clears read-only flags (shortcuts are created read-only) so a test's
// temporary folder can be removed afterwards. Links are not followed.
inline void makeWritable(const QString &root)
{
    QDirIterator it(root, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot | QDir::NoSymLinks,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString p = it.next();
        QFile::setPermissions(p, QFile::permissions(p) | QFileDevice::WriteOwner | QFileDevice::WriteUser);
    }
}

// A directory junction (no special rights needed on Windows).
inline bool makeJunction(const QString &link, const QString &target)
{
#ifdef Q_OS_WIN
    QProcess p;
    p.start(QStringLiteral("cmd.exe"),
            {QStringLiteral("/c"), QStringLiteral("mklink"), QStringLiteral("/J"),
             QDir::toNativeSeparators(link), QDir::toNativeSeparators(target)});
    return p.waitForFinished(10000) && p.exitCode() == 0 && QFileInfo(link).isJunction();
#else
    return QFile::link(target, link);
#endif
}

// A true symbolic link. On Windows this needs Developer Mode or admin rights;
// returns false if the system refuses.
inline bool makeSymlink(const QString &link, const QString &target, bool directory)
{
#ifdef Q_OS_WIN
    DWORD flags = 0x2; // SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE
    if (directory) {
        flags |= 0x1; // SYMBOLIC_LINK_FLAG_DIRECTORY
    }
    const std::wstring l = QDir::toNativeSeparators(link).toStdWString();
    const std::wstring t = QDir::toNativeSeparators(target).toStdWString();
    return CreateSymbolicLinkW(l.c_str(), t.c_str(), flags) != 0 && QFileInfo(link).isSymLink();
#else
    Q_UNUSED(directory)
    return QFile::link(target, link);
#endif
}

inline void makeHidden(const QString &path)
{
#ifdef Q_OS_WIN
    const std::wstring p = QDir::toNativeSeparators(path).toStdWString();
    SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_HIDDEN);
#else
    Q_UNUSED(path)
#endif
}

// Holds a file open with no sharing, as another program might. While it is
// alive the file cannot be read, renamed or deleted by anyone else.
class Lock {
public:
    explicit Lock(const QString &path)
    {
#ifdef Q_OS_WIN
        const std::wstring p = QDir::toNativeSeparators(path).toStdWString();
        m_handle = CreateFileW(p.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
#else
        Q_UNUSED(path)
#endif
    }
    ~Lock()
    {
#ifdef Q_OS_WIN
        if (m_handle != INVALID_HANDLE_VALUE) {
            CloseHandle(m_handle);
        }
#endif
    }
    Lock(const Lock &) = delete;
    Lock &operator=(const Lock &) = delete;
    bool held() const
    {
#ifdef Q_OS_WIN
        return m_handle != INVALID_HANDLE_VALUE;
#else
        return false;
#endif
    }

private:
#ifdef Q_OS_WIN
    HANDLE m_handle = INVALID_HANDLE_VALUE;
#endif
};

} // namespace fstest
