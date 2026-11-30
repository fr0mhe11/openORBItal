#pragma once

#include "Config.h"
#include "Cooldown.h"
#include "Models.h"
#include "OrbiClient.h"
#include "Pacer.h"

#include <QObject>
#include <QSet>
#include <QTimer>
#include <QVector>

#include <optional>

namespace orbi {

// Async sequential post deleter mirroring `deleter.py`.
class BatchDeleter : public QObject {
    Q_OBJECT
public:
    explicit BatchDeleter(QObject *parent = nullptr);

    [[nodiscard]] bool running() const { return m_running; }

    void start(
        OrbiClient *client,
        const QVector<Post> &rows,
        bool dryRun = true,
        int cooldownSec = config::kDeleteCooldownSec,
        bool safeMode = false,
        int cooldownTickMs = 1000,
        std::optional<qint64> paceOverrideMs = std::nullopt,
        const QSet<QString> &lockedIds = {});

    void requestStop();

Q_SIGNALS:
    void rowDone(const orbi::ActionResult &result);
    void progress(int done, int total);
    void cooldownTick(int remainingSeconds);
    void finished(const orbi::BatchSummary &summary);
    void failed(const QString &message);

private:
    void scheduleNextRow();
    void dispatchCurrentRow();
    void handleRowAttemptResult(const ActionResult &result);
    void finalizeCurrentRow(const ActionResult &result, bool cancelledDuringCooldown);
    void finishBatch();

    static ActionResult classifyHttpReply(
        const QString &postId,
        int httpStatus,
        const QByteArray &body,
        const QByteArray &retryAfterHeader,
        const QString &networkErrorString);
    static QString extractErrorMessage(int httpStatus, const QByteArray &body);

    OrbiClient *m_client = nullptr;
    QVector<Post> m_rows;
    QSet<QString> m_lockedIds;
    bool m_dryRun = true;
    int m_maxRetries = 0;

    QTimer m_paceTimer;
    Pacer m_pacer;
    Cooldown m_cooldown;

    bool m_running = false;
    bool m_stopRequested = false;
    bool m_inFlight = false;
    int m_currentIndex = 0;
    int m_doneCount = 0;
    int m_rowRetriesUsed = 0;
    int m_consecutiveFailures = 0;
    ActionResult m_lastRateLimitedResult;
    BatchSummary m_summary;
};

} // namespace orbi

