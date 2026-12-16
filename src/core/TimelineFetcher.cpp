#include "TimelineFetcher.h"
#include "Selectors.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>

#include <algorithm>

namespace orbi {

TimelineFetcher::TimelineFetcher(QObject *parent)
    : QObject(parent)
{
    m_paceTimer.setSingleShot(true);
    connect(&m_paceTimer, &QTimer::timeout, this, &TimelineFetcher::fetchCurrentPage);
}

void TimelineFetcher::start(
    OrbiClient *client,
    int limit,
    bool safeMode,
    std::optional<qint64> paceOverrideMs,
    const QSet<QString> &lockedIdsToExcludeFromLimit,
    int rateLimitSecondMs)
{
    if (m_running) {
        return;
    }
    if (!client || !client->isLoggedIn()) {
        Q_EMIT failed(QStringLiteral("로그인 먼저 하세요."));
        return;
    }

    m_client = client;
    m_uid = client->userId();
    m_limit = limit > 0 ? limit : config::kMaxFetchPosts;
    m_page = 0;
    m_offset = 0;
    m_pageSize = safeMode ? std::nullopt : std::optional<int>(config::kTimelinePageSize);
    m_consecutiveRateLimits = 0;
    m_rateLimitSecondMs = std::max(1, rateLimitSecondMs);
    m_seenIds.clear();
    m_lockedIds.clear();
    for (const QString &rawId : lockedIdsToExcludeFromLimit) {
        if (const auto norm = selectors::normalizeLockId(rawId); norm.has_value()) {
            m_lockedIds.insert(*norm);
        }
    }
    m_unlockedCount = 0;
    m_limitReached = false;
    m_posts.clear();
    m_stopRequested = false;
    m_inFlight = false;
    m_running = true;

    if (paceOverrideMs.has_value()) {
        m_pacer = Pacer::fixed(*paceOverrideMs);
    } else if (safeMode) {
        m_pacer = Pacer::fixed(config::kListSafeModeDelayMs);
    } else {
        m_pacer = Pacer(config::kListPaceStartMs, config::kListPaceFloorMs);
    }

    scheduleNextPage();
}

void TimelineFetcher::requestStop()
{
    if (!m_running) {
        return;
    }
    m_stopRequested = true;
    if (m_paceTimer.isActive()) {
        m_paceTimer.stop();
        if (!m_inFlight) {
            finishSuccess();
        }
    }
}

void TimelineFetcher::scheduleNextPage()
{
    if (!m_running) {
        return;
    }
    if (m_stopRequested || m_page >= config::kMaxPages) {
        finishSuccess();
        return;
    }

    const qint64 delay = m_pacer.delayBeforeNextMs();
    m_paceTimer.start(static_cast<int>(delay));
}

void TimelineFetcher::fetchCurrentPage()
{
    if (!m_running) {
        return;
    }
    if (m_stopRequested) {
        finishSuccess();
        return;
    }

    const QString urlStr = selectors::timelineUrl(m_uid, m_offset, m_pageSize);
    m_pacer.markRequestStart();
    m_inFlight = true;

    QNetworkReply *reply = m_client->networkManager()->get(
        m_client->makeGetRequest(QUrl(urlStr)));

    connect(reply, &QNetworkReply::finished, this, [this, reply, urlStr]() {
        reply->deleteLater();
        m_inFlight = false;

        if (!m_running) {
            return;
        }

        const int httpStatus =
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();

        // An expired session redirects the API call to login.orbi.kr; without this
        // check it surfaced as a confusing "응답을 해석할 수 없습니다" after a retry.
        if (reply->url().host().compare(QLatin1String(config::kLoginHost), Qt::CaseInsensitive) == 0) {
            Q_EMIT sessionExpired();
            finishError(QStringLiteral("세션이 만료되었습니다. 다시 로그인하세요."));
            return;
        }

        // 429: back off and retry same offset without dropping `limit` probe.
        // Honour Retry-After; without it wait kMinCooldownSec * attempt. The
        // pacer alone is not enough (a fixed safe-mode pacer never backs off).
        if (httpStatus == 429) {
            ++m_consecutiveRateLimits;
            m_pacer.onRateLimited();
            if (m_consecutiveRateLimits > config::kListRateLimitRetries) {
                finishError(QStringLiteral("429 Too Many Requests: %1").arg(urlStr));
                return;
            }
            if (m_stopRequested) {
                finishSuccess();
                return;
            }
            const double waitSec = selectors::parseRetryAfterSeconds(reply->rawHeader("Retry-After"))
                                       .value_or(static_cast<double>(config::kMinCooldownSec)
                                                 * m_consecutiveRateLimits);
            const qint64 waitMs = std::max(
                m_pacer.delayBeforeNextMs(),
                static_cast<qint64>(waitSec * m_rateLimitSecondMs));
            m_paceTimer.start(static_cast<int>(waitMs));
            return;
        }

        auto handlePageError = [&](const QString &errMsg) {
            if (m_pageSize.has_value()) {
                // One-time fallback: drop `limit` probe for the rest of the walk.
                m_pageSize = std::nullopt;
                scheduleNextPage();
                return;
            }
            finishError(errMsg);
        };

        if (httpStatus == 0) {
            handlePageError(QStringLiteral("요청 실패: %1 (%2)").arg(urlStr, reply->errorString()));
            return;
        }
        if (httpStatus >= 400) {
            handlePageError(QStringLiteral("요청 실패: %1 (HTTP %2)").arg(urlStr).arg(httpStatus));
            return;
        }

        QJsonParseError parseErr{};
        const QJsonDocument doc = QJsonDocument::fromJson(body, &parseErr);
        if (parseErr.error != QJsonParseError::NoError || !doc.isObject()) {
            handlePageError(QStringLiteral("응답을 해석할 수 없습니다: %1").arg(urlStr));
            return;
        }

        const QJsonObject payload = doc.object();
        if (!payload.value(QStringLiteral("success")).toBool(false)) {
            handlePageError(QStringLiteral("요청이 거부되었습니다: %1").arg(urlStr));
            return;
        }

        m_consecutiveRateLimits = 0;
        m_pacer.onSuccess();
        ++m_page;

        const QJsonObject data = payload.value(QStringLiteral("data")).toObject();
        const QJsonArray items = data.value(QStringLiteral("posts")).toArray();
        if (items.isEmpty()) {
            finishSuccess();
            return;
        }

        int newOnPage = 0;
        bool hitLimit = false;
        for (const QJsonValue &val : items) {
            if (!val.isObject()) {
                continue;
            }
            const QJsonObject item = val.toObject();
            const QString rawUrl = item.value(QStringLiteral("url")).toString();
            const auto postId = selectors::postIdFromUrl(rawUrl);
            if (!postId.has_value() || m_seenIds.contains(*postId)) {
                continue;
            }

            m_seenIds.insert(*postId);
            ++newOnPage;

            // Defensive author check matching scraper.py
            const QJsonObject author = item.value(QStringLiteral("author")).toObject();
            const QJsonValue iminVal = author.value(QStringLiteral("imin"));
            const QString authorId = iminVal.isDouble()
                ? QString::number(static_cast<qint64>(iminVal.toDouble()))
                : iminVal.toString();
            if (!authorId.isEmpty() && authorId != m_uid) {
                continue;
            }

            Post post;
            post.id = *postId;
            post.title = item.value(QStringLiteral("title")).toString();
            post.url = selectors::canonicalPostUrl(rawUrl);
            post.createdAt = selectors::formatCreatedAt(
                item.value(QStringLiteral("created_at")).toString());
            const bool isLocked = !m_lockedIds.isEmpty()
                && m_lockedIds.contains(selectors::unpadded(*postId));
            m_posts.append(std::move(post));

            if (!isLocked) {
                ++m_unlockedCount;
            }
            // When locked IDs are excluded from the fetch cap (e.g. Delete Mode with 300+
            // locked posts), keep walking until `m_limit` unlocked posts are collected.
            // Count only own posts kept in m_posts; other authors' items that the
            // timeline returns must not eat into the cap.
            const int counted = m_lockedIds.isEmpty()
                ? static_cast<int>(m_posts.size())
                : m_unlockedCount;
            if (counted >= m_limit) {
                hitLimit = true;
                m_limitReached = true;
                break;
            }
        }

        Q_EMIT progress(static_cast<int>(m_posts.size()), m_page);

        if (hitLimit || m_stopRequested) {
            finishSuccess();
            return;
        }

        const QJsonValue nextOffsetVal = data.value(QStringLiteral("offset"));
        if (newOnPage == 0 || nextOffsetVal.isNull() || nextOffsetVal.isUndefined()) {
            finishSuccess();
            return;
        }

        const qint64 nextOffset = nextOffsetVal.isString()
            ? nextOffsetVal.toString().toLongLong()
            : static_cast<qint64>(nextOffsetVal.toDouble());
        if (nextOffset == m_offset) {
            finishSuccess();
            return;
        }

        m_offset = nextOffset;
        scheduleNextPage();
    });
}

void TimelineFetcher::finishSuccess()
{
    m_running = false;
    m_paceTimer.stop();
    if (m_posts.isEmpty() && !m_stopRequested) {
        Q_EMIT failed(QStringLiteral("글을 하나도 찾지 못했습니다."));
        return;
    }
    Q_EMIT finished(m_posts, m_stopRequested);
}

void TimelineFetcher::finishError(const QString &message)
{
    m_running = false;
    m_paceTimer.stop();
    Q_EMIT failed(message);
}

} // namespace orbi

