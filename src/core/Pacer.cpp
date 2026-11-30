#include "Pacer.h"

#include <algorithm>
#include <cmath>

namespace orbi {

Pacer::Pacer(
    qint64 startMs,
    qint64 floorMs,
    qint64 ceilingMs,
    int speedupAfter,
    double backoffFactor,
    ClockFn clock)
    : m_floorMs(std::max<qint64>(0, floorMs))
    , m_ceilingMs(std::max(m_floorMs, ceilingMs))
    , m_intervalMs(std::clamp(startMs, m_floorMs, m_ceilingMs))
    , m_speedupAfter(std::max(1, speedupAfter))
    , m_backoffFactor(std::max(1.0, backoffFactor))
    , m_clock(std::move(clock))
{
    m_timer.start();
}

Pacer Pacer::fixed(qint64 delayMs, ClockFn clock)
{
    return Pacer(
        delayMs,
        delayMs,
        delayMs,
        config::kPaceSpeedupAfter,
        config::kPaceBackoffFactor,
        std::move(clock));
}

qint64 Pacer::nowMs() const
{
    if (m_clock) {
        return m_clock();
    }
    return m_timer.elapsed();
}

qint64 Pacer::delayBeforeNextMs() const
{
    if (!m_lastStartMs.has_value()) {
        return 0;
    }
    const qint64 elapsed = nowMs() - *m_lastStartMs;
    return std::max<qint64>(0, m_intervalMs - elapsed);
}

void Pacer::markRequestStart()
{
    m_lastStartMs = nowMs();
}

void Pacer::onRateLimited()
{
    if (!adaptive()) {
        return;
    }
    const auto backed = static_cast<qint64>(std::llround(static_cast<double>(m_intervalMs) * m_backoffFactor));
    m_intervalMs = std::min(m_ceilingMs, backed);
    m_streak = 0;
}

void Pacer::onSuccess()
{
    if (!adaptive()) {
        return;
    }
    ++m_streak;
    if (m_streak >= m_speedupAfter) {
        m_streak = 0;
        const qint64 step = std::max<qint64>(1, m_floorMs / 2);
        m_intervalMs = std::max(m_floorMs, m_intervalMs - step);
    }
}

void Pacer::onResult(const ActionResult &result)
{
    if (result.status == ActionStatus::RateLimited) {
        onRateLimited();
    } else {
        onSuccess();
    }
}

} // namespace orbi

