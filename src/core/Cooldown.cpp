#include "Cooldown.h"

#include <algorithm>
#include <cmath>

namespace orbi {

Cooldown::Cooldown(int defaultSeconds, QObject *parent)
    : QObject(parent)
    , m_defaultSeconds(std::max(defaultSeconds, config::kMinCooldownSec))
{
    m_timer.setSingleShot(false);
    connect(&m_timer, &QTimer::timeout, this, &Cooldown::onTimeout);
}

void Cooldown::setDefaultSeconds(int seconds)
{
    m_defaultSeconds = std::max(seconds, config::kMinCooldownSec);
}

void Cooldown::start(std::optional<double> overrideSeconds)
{
    m_timer.stop();
    m_cancelled = false;
    m_active = true;

    m_remaining = overrideSeconds.has_value()
        ? std::max(1, static_cast<int>(std::llround(*overrideSeconds)))
        : m_defaultSeconds;

    Q_EMIT tick(m_remaining);
    m_timer.start(m_tickIntervalMs);
}

void Cooldown::cancel()
{
    m_cancelled = true;
    if (!m_active) {
        return;
    }
    m_timer.stop();
    m_active = false;
    Q_EMIT tick(0);
    Q_EMIT finished(true);
}

void Cooldown::onTimeout()
{
    if (!m_active || m_cancelled) {
        m_timer.stop();
        return;
    }
    --m_remaining;
    if (m_remaining <= 0) {
        m_timer.stop();
        m_active = false;
        Q_EMIT tick(0);
        Q_EMIT finished(false);
        return;
    }
    Q_EMIT tick(m_remaining);
}

} // namespace orbi

