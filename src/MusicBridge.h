#pragma once

#include <QByteArray>
#include <QObject>
#include <QProcess>

// Runs the eSheepAudio helper while music dancing is switched on, and passes
// each line it prints to the QML function musicMessage() on the pet window.
//
// The helper listens to the computer's audio output (WASAPI loopback) and
// reports only beats, tempo and a few loudness and tone measures. See
// docs/UI_INTEGRATION.md.
class MusicBridge : public QObject
{
    Q_OBJECT

public:
    explicit MusicBridge(QObject *root, QObject *parent = nullptr);
    ~MusicBridge() override;

public slots:
    // Connected to the pet window's musicListeningChanged(bool) signal.
    void setListening(bool on);

private slots:
    void onReadyRead();
    void onFinished(int exitCode, QProcess::ExitStatus status);

private:
    void start();
    void stop();

    QObject *m_root;
    QProcess m_process;
    QByteArray m_buffer;
    bool m_wanted = false;
    int m_restarts = 0;
};
