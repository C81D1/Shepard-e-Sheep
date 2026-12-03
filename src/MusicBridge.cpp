#include "MusicBridge.h"

#include <QCoreApplication>
#include <QDebug>
#include <QFileInfo>
#include <QMetaObject>
#include <QStringList>
#include <QTimer>
#include <QVariant>

MusicBridge::MusicBridge(QObject *root, QObject *parent)
    : QObject(parent)
    , m_root(root)
{
    connect(&m_process, &QProcess::readyReadStandardOutput, this, &MusicBridge::onReadyRead);
    connect(&m_process,
            QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this,
            &MusicBridge::onFinished);
}

MusicBridge::~MusicBridge()
{
    stop();
}

void MusicBridge::setListening(bool on)
{
    m_wanted = on;
    if (on) {
        m_restarts = 0;
        start();
    } else {
        stop();
    }
}

void MusicBridge::start()
{
    if (m_process.state() != QProcess::NotRunning) {
        return;
    }

    const QString exe = QCoreApplication::applicationDirPath() + QStringLiteral("/eSheepAudio.exe");
    if (!QFileInfo::exists(exe)) {
        qWarning() << "[eSheep] audio helper not found:" << exe;
        return;
    }

    m_buffer.clear();
    // The helper exits by itself when its stdin closes, so it never outlives us.
    m_process.start(exe, QStringList{QStringLiteral("--exit-on-stdin-close")});
}

void MusicBridge::stop()
{
    m_wanted = false;
    if (m_process.state() == QProcess::NotRunning) {
        return;
    }
    m_process.closeWriteChannel();
    if (!m_process.waitForFinished(1500)) {
        m_process.kill();
        m_process.waitForFinished(1000);
    }
}

void MusicBridge::onReadyRead()
{
    m_buffer += m_process.readAllStandardOutput();
    int newline = m_buffer.indexOf('\n');
    while (newline >= 0) {
        const QByteArray line = m_buffer.left(newline).trimmed();
        m_buffer.remove(0, newline + 1);
        if (!line.isEmpty()) {
            m_restarts = 0;
            QMetaObject::invokeMethod(m_root,
                                      "musicMessage",
                                      Q_ARG(QVariant, QVariant(QString::fromUtf8(line))));
        }
        newline = m_buffer.indexOf('\n');
    }
}

void MusicBridge::onFinished(int exitCode, QProcess::ExitStatus status)
{
    Q_UNUSED(exitCode)
    Q_UNUSED(status)
    // If it dies while wanted, try again a few times, then give up quietly.
    if (m_wanted && m_restarts < 5) {
        ++m_restarts;
        QTimer::singleShot(1500, this, &MusicBridge::start);
    }
}
