#include "BatchDeleter.h"
#include "Selectors.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSet>

namespace orbi {

namespace {

bool isRowRefusedCode(int code)
{
    return code == 400 || code == 404 || code == 409 || code == 410 || code == 422;
}

} // namespace

BatchDeleter::BatchDeleter(QObject *parent)
    : QObject(parent)
{
    m_paceTimer.setSingleShot(true);
    connect(&m_paceTimer, &QTimer::timeout, this, &BatchDeleter::dispatchCurrentRow);

    connect(&m_cooldown, &Cooldown::tick, this, &BatchDeleter::cooldownTick);
    connect(&m_cooldown, &Cooldown::finished, this, [this](bool cancelled) {
        if (!m_running) {
            return;
        }
        if (cancelled || m_stopRequested) {
            finalizeCurrentRow(m_lastRateLimitedResult, true);
            return;
        }
        dispatchCurrentRow();
    });
}

void BatchDeleter::start(
    OrbiClient *client,
    const QVector<Post> &rows,
    bool dryRun,
    int cooldownSec,
    bool safeMode,
    int cooldownTickMs,
    std::optional<qint64> paceOverrideMs,
    const QSet<QString> &lockedIds)
{
    if (m_running) {
        return;
    }
    if (!dryRun && (!client || !client->isLoggedIn())) {
        Q_EMIT failed(QStringLiteral("로그인 먼저 하세요."));
        return;
    }
    if (rows.size() > config::kMaxBatch) {
        Q_EMIT failed(QStringLiteral("한 번에 %1개까지만 처리합니다").arg(config::kMaxBatch));
        return;
    }

    m_client = client;
    m_rows = rows;
    m_lockedIds.clear();
    for (const QString &rawId : lockedIds) {
        if (const auto norm = selectors::normalizeLockId(rawId); norm.has_value()) {
            m_lockedIds.insert(*norm);
        }
    }
    m_dryRun = dryRun;
    m_maxRetries = dryRun ? 0 : config::kRateLimitRetries;

    m_cooldown.setDefaultSeconds(cooldownSec);
    m_cooldown.setTickIntervalMs(cooldownTickMs);

    if (paceOverrideMs.has_value()) {
        m_pacer = Pacer::fixed(*paceOverrideMs);
    } else if (safeMode) {
        m_pacer = Pacer::fixed(config::kSafeModeDelayMs);
    } else {
        m_pacer = Pacer();
    }

    m_running = true;
    m_stopRequested = false;
    m_inFlight = false;
    m_currentIndex = 0;
    m_doneCount = 0;
    m_rowRetriesUsed = 0;
    m_consecutiveFailures = 0;
    m_summary = BatchSummary{};

    scheduleNextRow();
}

void BatchDeleter::requestStop()
{
    if (!m_running) {
        return;
    }
    m_stopRequested = true;
    if (m_cooldown.active()) {
        m_cooldown.cancel();
        return;
    }
    if (m_paceTimer.isActive()) {
        m_paceTimer.stop();
        if (!m_inFlight) {
            m_summary.aborted = true;
            finishBatch();
        }
    }
}

void BatchDeleter::scheduleNextRow()
{
    if (!m_running) {
        return;
    }
    if (m_currentIndex >= m_rows.size()) {
        finishBatch();
        return;
    }
    if (m_stopRequested) {
        m_summary.aborted = true;
        finishBatch();
        return;
    }

    m_rowRetriesUsed = 0;
    if (m_dryRun) {
        m_paceTimer.start(0);
    } else {
        m_paceTimer.start(static_cast<int>(m_pacer.delayBeforeNextMs()));
    }
}

void BatchDeleter::dispatchCurrentRow()
{
    if (!m_running) {
        return;
    }
    if (m_stopRequested) {
        m_summary.aborted = true;
        finishBatch();
        return;
    }

    const Post &row = m_rows[m_currentIndex];
    const QString urlStr = selectors::deletePostUrl(row.id);

    // Hard engine-level lock guard: locked posts can never be deleted.
    if (m_lockedIds.contains(selectors::unpadded(row.id))) {
        ActionResult res;
        res.id = row.id;
        res.status = ActionStatus::Skipped;
        res.message = QStringLiteral("삭제 잠금으로 보호됨");
        finalizeCurrentRow(res, false);
        return;
    }

    if (m_dryRun) {
        ActionResult res;
        res.id = row.id;
        res.status = ActionStatus::SkippedDryRun;
        res.message = QStringLiteral("모의 실행: POST %1").arg(urlStr);
        finalizeCurrentRow(res, false);
        return;
    }

    if (m_rowRetriesUsed == 0) {
        m_pacer.markRequestStart();
    }
    m_inFlight = true;

    QNetworkReply *reply = m_client->networkManager()->post(
        m_client->makeDeleteRequest(QUrl(urlStr)),
        QByteArray{});

    connect(reply, &QNetworkReply::finished, this, [this, reply, postId = row.id]() {
        reply->deleteLater();
        m_inFlight = false;

        if (!m_running) {
            return;
        }

        const int httpStatus =
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        const QByteArray retryAfter = reply->rawHeader("Retry-After");
        const QString errStr = reply->errorString();

        const ActionResult result =
            classifyHttpReply(postId, httpStatus, body, retryAfter, errStr);
        handleRowAttemptResult(result);
    });
}

void BatchDeleter::handleRowAttemptResult(const ActionResult &result)
{
    if (result.status == ActionStatus::RateLimited && m_rowRetriesUsed < m_maxRetries) {
        if (m_stopRequested) {
            finalizeCurrentRow(result, true);
            return;
        }
        ++m_rowRetriesUsed;
        m_lastRateLimitedResult = result;
        m_cooldown.start(result.retryAfterSec);
        return;
    }

    finalizeCurrentRow(result, false);
}

void BatchDeleter::finalizeCurrentRow(const ActionResult &result, bool cancelledDuringCooldown)
{
    if (!m_dryRun) {
        m_pacer.onResult(result);
    }

    m_summary.add(result);
    ++m_doneCount;
    Q_EMIT rowDone(result);
    Q_EMIT progress(m_doneCount, static_cast<int>(m_rows.size()));

    if (result.sessionExpired) {
        m_summary.sessionExpired = true;
        m_summary.aborted = true;
        finishBatch();
        return;
    }

    if (cancelledDuringCooldown || m_stopRequested) {
        m_summary.aborted = true;
        finishBatch();
        return;
    }

    if (!m_dryRun && result.status == ActionStatus::RateLimited) {
        // Every retry came back rate limited; remaining rows would too.
        m_summary.aborted = true;
        finishBatch();
        return;
    }

    if (result.status == ActionStatus::Failed) {
        ++m_consecutiveFailures;
        if (m_consecutiveFailures >= config::kMaxConsecutiveFailures) {
            m_summary.aborted = true;
            finishBatch();
            return;
        }
    } else {
        m_consecutiveFailures = 0;
    }

    ++m_currentIndex;
    scheduleNextRow();
}

void BatchDeleter::finishBatch()
{
    m_running = false;
    m_paceTimer.stop();
    if (m_cooldown.active()) {
        m_cooldown.cancel();
    }
    Q_EMIT finished(m_summary);
}

ActionResult BatchDeleter::classifyHttpReply(
    const QString &postId,
    int httpStatus,
    const QByteArray &body,
    const QByteArray &retryAfterHeader,
    const QString &networkErrorString)
{
    if (httpStatus == 0) {
        return {postId, ActionStatus::Failed, QStringLiteral("요청 오류: %1").arg(networkErrorString), std::nullopt};
    }
    if (httpStatus >= 300 && httpStatus < 400) {
        return {postId, ActionStatus::Failed, QStringLiteral("세션이 만료되었습니다. 다시 로그인하세요."), std::nullopt, true};
    }
    if (httpStatus == 429) {
        return {
            postId,
            ActionStatus::RateLimited,
            QStringLiteral("429 Too Many Requests"),
            selectors::parseRetryAfterSeconds(retryAfterHeader),
        };
    }
    if (isRowRefusedCode(httpStatus)) {
        return {postId, ActionStatus::Skipped, extractErrorMessage(httpStatus, body), std::nullopt};
    }
    if (httpStatus >= 400) {
        return {postId, ActionStatus::Failed, extractErrorMessage(httpStatus, body), std::nullopt};
    }
    return {postId, ActionStatus::Deleted, QStringLiteral("HTTP %1").arg(httpStatus), std::nullopt};
}

QString BatchDeleter::extractErrorMessage(int httpStatus, const QByteArray &body)
{
    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (doc.isObject()) {
        const QString msg = doc.object().value(QStringLiteral("message")).toString();
        if (!msg.isEmpty()) {
            return QStringLiteral("HTTP %1: %2").arg(httpStatus).arg(msg);
        }
    }
    return QStringLiteral("HTTP %1").arg(httpStatus);
}

} // namespace orbi

