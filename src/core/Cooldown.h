#pragma once

#include "Config.h"

#include <QObject>
#include <QTimer>

#include <optional>

namespace orbi {

// Interruptible 1-second tick countdown used after HTTP 429 on destructive requests.
class Cooldown : public QObject {
    Q_OBJECT
public:
    explicit Cooldown(int defaultSeconds = config::kDeleteCooldownSec, QObject *parent = nullptr);

    [[nodiscard]] int defaultSeconds() const { return m_defaultSeconds; }
    void setDefaultSeconds(int seconds);

    // Override tick interval (default 1000ms) for fast unit tests.
    void setTickIntervalMs(int ms) { m_tickIntervalMs = ms; }

    [[nodiscard]] bool active() const { return m_active; }
    [[nodiscard]] bool cancelled() const { return m_cancelled; }

    void start(std::optional<double> overrideSeconds = std::nullopt);
    void cancel();

Q_SIGNALS:
    void tick(int remainingSeconds);
    void finished(bool cancelled);

private:
    void onTimeout();

    int m_defaultSeconds;
    int m_tickIntervalMs = 1000;
    int m_remaining = 0;
    bool m_active = false;
    bool m_cancelled = false;
    QTimer m_timer;
};

} // namespace orbi

