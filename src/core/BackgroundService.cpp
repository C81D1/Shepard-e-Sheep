#include "core/BackgroundService.h"

#include <algorithm>

namespace esheep {

BackgroundService::BackgroundService(QObject *parent)
    : QObject(parent)
{
    m_timer.setTimerType(Qt::VeryCoarseTimer); // low wake-ups; exact timing doesn't matter
    connect(&m_timer, &QTimer::timeout, this, &BackgroundService::due);
}

void BackgroundService::start(int intervalMs)
{
    m_timer.start(std::max(1000, intervalMs));
}

void BackgroundService::stop()
{
    m_timer.stop();
}

} // namespace esheep
