#pragma once

#include "Config.h"
#include "Models.h"
#include "OrbiClient.h"
#include "Pacer.h"

#include <QObject>
#include <QSet>
#include <QTimer>
#include <QVector>

#include <optional>

namespace orbi {

// Async cursor-paginated timeline fetcher mirroring `scraper.py`.
class TimelineFetcher : public QObject {
    Q_OBJECT
public:
    explicit TimelineFetcher(QObject *parent = nullptr);

    [[nodiscard]] bool running() const { return m_running; }
    // True when the last walk stopped because it collected `limit` posts.
    [[nodiscard]] bool limitReached() const { return m_limitReached; }

    void start(
        OrbiClient *client,
        int limit = config::kMaxFetchPosts,
        bool safeMode = false,
        std::optional<qint64> paceOverrideMs = std::nullopt,
        const QSet<QString> &lockedIdsToExcludeFromLimit = {},
        int rateLimitSecondMs = 1000);

    // Stops cleanly between pages and emits already-fetched posts.
    void requestStop();

Q_SIGNALS:
    void progress(int rowsSoFar, int pagesFetched);
    void finished(const QVector<orbi::Post> &posts, bool stoppedEarly);
    void failed(const QString &message);
    // Emitted right before failed() when the API bounced us to the login page.
    void sessionExpired();

private:
    void scheduleNextPage();
    void fetchCurrentPage();
    void finishSuccess();
    void finishError(const QString &message);

    OrbiClient *m_client = nullptr;
    QTimer m_paceTimer;
    Pacer m_pacer;

    bool m_running = false;
    bool m_stopRequested = false;
    bool m_inFlight = false;

    QString m_uid;
    int m_limit = config::kMaxFetchPosts;
    int m_page = 0;
    qint64 m_offset = 0;
    std::optional<int> m_pageSize;
    int m_consecutiveRateLimits = 0;
    int m_rateLimitSecondMs = 1000; // length of one 429 cooldown "second" (tests shrink it)

    QSet<QString> m_seenIds;
    QSet<QString> m_lockedIds;
    int m_unlockedCount = 0;
    bool m_limitReached = false;
    QVector<Post> m_posts;
};

} // namespace orbi

