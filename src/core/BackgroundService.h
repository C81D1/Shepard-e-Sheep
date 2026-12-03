#pragma once

#include <QObject>
#include <QTimer>

namespace esheep {

// Asks for a fresh look at the computer every so often while the app runs:
// the watched folders, storage, startup programs and security checks. It
// only emits due(); whoever listens does the work (on the file worker
// thread), so it never blocks the UI.
class BackgroundService : public QObject
{
    Q_OBJECT

public:
    static constexpr int defaultIntervalMs = 10 * 60 * 1000; // ten minutes

    explicit BackgroundService(QObject *parent = nullptr);

    void start(int intervalMs = defaultIntervalMs);
    void stop();
    bool isRunning() const { return m_timer.isActive(); }
    int intervalMs() const { return m_timer.interval(); }

signals:
    void due();

private:
    QTimer m_timer;
};

} // namespace esheep
