#pragma once

#include "Config.h"
#include "Models.h"

#include <QElapsedTimer>

#include <functional>
#include <optional>

namespace orbi {

// Non-blocking adaptive rate-based request pacer (AIMD).
// Mirrors Python `pacing.Pacer` while fitting Qt's event-loop timer model.
class Pacer {
public:
    using ClockFn = std::function<qint64()>;

    explicit Pacer(
        qint64 startMs = config::kPaceStartMs,
        qint64 floorMs = config::kPaceFloorMs,
        qint64 ceilingMs = config::kPaceCeilingMs,
        int speedupAfter = config::kPaceSpeedupAfter,
        double backoffFactor = config::kPaceBackoffFactor,
        ClockFn clock = {});

    static Pacer fixed(qint64 delayMs, ClockFn clock = {});

    [[nodiscard]] qint64 intervalMs() const { return m_intervalMs; }
    [[nodiscard]] bool adaptive() const { return m_ceilingMs > m_floorMs; }

    // Milliseconds to wait before starting the next request (0 for the first request).
    [[nodiscard]] qint64 delayBeforeNextMs() const;

    // Record the timestamp when the next request actually starts.
    void markRequestStart();

    void onRateLimited();
    void onSuccess();
    void onResult(const ActionResult &result);

private:
    qint64 nowMs() const;

    qint64 m_floorMs;
    qint64 m_ceilingMs;
    qint64 m_intervalMs;
    int m_speedupAfter;
    double m_backoffFactor;
    int m_streak = 0;
    std::optional<qint64> m_lastStartMs;
    ClockFn m_clock;
    QElapsedTimer m_timer;
};

} // namespace orbi

