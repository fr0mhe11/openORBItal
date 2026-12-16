#include "MockNetwork.h"
#include "core/BatchDeleter.h"
#include "core/OrbiClient.h"
#include "core/TimelineFetcher.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QtTest>

using namespace orbi;
using namespace orbi::test;

class TestNetworkFlows : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void login_successAndJsonError()
    {
        // Success path
        {
            MockNetworkAccessManager nam([](const RecordedRequest &rec) -> MockResponse {
                const QString url = rec.request.url().toString();
                if (url == QLatin1String(config::kLoginPostUrl)) {
                    return {200, R"({"success":true})", {}, QNetworkReply::NoError, {}};
                }
                if (url == QLatin1String(config::kSite)) {
                    return {200, R"(<script>user_id: "55555"</script>)", {}, QNetworkReply::NoError, {}};
                }
                return {404, {}, {}, QNetworkReply::NoError, {}};
            });

            OrbiClient client(&nam);
            QSignalSpy okSpy(&client, &OrbiClient::loggedIn);
            client.login(QStringLiteral("alice"), QStringLiteral("secret"));
            QVERIFY(okSpy.wait(1000));
            QVERIFY(client.isLoggedIn());
            QCOMPARE(client.userId(), QStringLiteral("55555"));
            QCOMPARE(nam.recorded.size(), 2);
            QCOMPARE(nam.recorded[0].request.rawHeader("X-Requested-With"), QByteArray("XMLHttpRequest"));
        }

        // Form body: '+', '%', '&', '=' and space in the password must all be percent-encoded
        {
            MockNetworkAccessManager nam([](const RecordedRequest &) -> MockResponse {
                return {401, R"({"message":"x"})", {}, QNetworkReply::NoError, {}};
            });
            OrbiClient client(&nam);
            QSignalSpy failSpy(&client, &OrbiClient::loginFailed);
            client.login(QStringLiteral("al+ice"), QStringLiteral("a+b c&d=%41한"));
            QVERIFY(failSpy.wait(1000));
            QCOMPARE(nam.recorded.size(), 1);
            QCOMPARE(nam.recorded[0].body,
                     QByteArray("url=https%3A%2F%2Forbi.kr%2F&username=al%2Bice"
                                "&password=a%2Bb%20c%26d%3D%2541%ED%95%9C"));
        }

        // 401 JSON message extraction
        {
            MockNetworkAccessManager nam([](const RecordedRequest &) -> MockResponse {
                return {401, R"({"message":"아이디 또는 비밀번호가 올바르지 않습니다."})", {}, QNetworkReply::NoError, {}};
            });

            OrbiClient client(&nam);
            QSignalSpy failSpy(&client, &OrbiClient::loginFailed);
            client.login(QStringLiteral("alice"), QStringLiteral("wrong"));
            QVERIFY(failSpy.wait(1000));
            QVERIFY(!client.isLoggedIn());
            QCOMPARE(failSpy.takeFirst().at(0).toString(),
                     QStringLiteral("아이디 또는 비밀번호가 올바르지 않습니다."));
        }
    }

    void webLogin_cookieFilteringHeaderParsingAndProfileFallback()
    {
        // Domain whitelist check
        QVERIFY(OrbiClient::isOrbiCookieDomain(QStringLiteral("orbi.kr")));
        QVERIFY(OrbiClient::isOrbiCookieDomain(QStringLiteral(".orbi.kr")));
        QVERIFY(OrbiClient::isOrbiCookieDomain(QStringLiteral("login.orbi.kr")));
        QVERIFY(OrbiClient::isOrbiCookieDomain(QStringLiteral("M.ORBI.KR.")));
        QVERIFY(!OrbiClient::isOrbiCookieDomain(QStringLiteral("apple.com")));
        QVERIFY(!OrbiClient::isOrbiCookieDomain(QStringLiteral("appleid.apple.com")));
        QVERIFY(!OrbiClient::isOrbiCookieDomain(QStringLiteral("kakao.com")));
        QVERIFY(!OrbiClient::isOrbiCookieDomain(QStringLiteral("evil-orbi.kr")));
        QVERIFY(!OrbiClient::isOrbiCookieDomain(QStringLiteral("orbi.kr.evil.com")));
        QVERIFY(!OrbiClient::isOrbiCookieDomain(QString()));

        // Cookie header parsing preserves '=' inside values (e.g. base64/JWT tokens)
        const QList<QNetworkCookie> parsed = OrbiClient::parseCookieHeader(
            QStringLiteral("sid=abc=def==; csrf=xyz123; malformed_no_eq; =noname"));
        QCOMPARE(parsed.size(), 2);
        QCOMPARE(parsed[0].name(), QByteArray("sid"));
        QCOMPARE(parsed[0].value(), QByteArray("abc=def=="));
        QCOMPARE(parsed[0].domain(), QStringLiteral(".orbi.kr"));
        QCOMPARE(parsed[1].name(), QByteArray("csrf"));
        QCOMPARE(parsed[1].value(), QByteArray("xyz123"));

        // Third-party cookies only -> rejected immediately with zero HTTP requests
        {
            MockNetworkAccessManager nam([](const RecordedRequest &) -> MockResponse {
                return {200, {}, {}, QNetworkReply::NoError, {}};
            });
            OrbiClient client(&nam);
            QSignalSpy failSpy(&client, &OrbiClient::loginFailed);

            QNetworkCookie appleCookie("myacinfo", "secret-apple");
            appleCookie.setDomain(QStringLiteral(".apple.com"));
            QNetworkCookie kakaoCookie("_kawlt", "secret-kakao");
            kakaoCookie.setDomain(QStringLiteral(".kakao.com"));

            client.loginWithCookies({appleCookie, kakaoCookie});
            QCOMPARE(failSpy.count(), 1);
            QCOMPARE(nam.recorded.size(), 0);
            QVERIFY(!client.isLoggedIn());
        }

        // Mixed cookies -> only orbi.kr cookie installed; fallback to /profile 302 Location succeeds
        {
            MockNetworkAccessManager nam([](const RecordedRequest &rec) -> MockResponse {
                const QString url = rec.request.url().toString();
                if (url == QLatin1String(config::kSite)) {
                    // Simulate homepage without GTM user_id so /profile fallback runs
                    return {200, "<html><body>ok</body></html>", {}, QNetworkReply::NoError, {}};
                }
                if (url == QLatin1String(config::kProfileUrl)) {
                    return {302, {}, {{"Location", "https://orbi.kr/profile/271828"}}, QNetworkReply::NoError, {}};
                }
                return {404, {}, {}, QNetworkReply::NoError, {}};
            });

            OrbiClient client(&nam);
            QSignalSpy okSpy(&client, &OrbiClient::loggedIn);

            QNetworkCookie appleCookie("myacinfo", "must-not-enter");
            appleCookie.setDomain(QStringLiteral(".apple.com"));
            QNetworkCookie orbiCookie("orbi_session", "valid-token");
            orbiCookie.setDomain(QStringLiteral(".orbi.kr"));
            orbiCookie.setPath(QStringLiteral("/"));

            client.loginWithCookies({appleCookie, orbiCookie});
            QVERIFY(okSpy.wait(1000));
            QVERIFY(client.isLoggedIn());
            QCOMPARE(client.userId(), QStringLiteral("271828"));

            // Ensure apple.com cookie was never stored in the jar
            const QList<QNetworkCookie> appleJar =
                nam.cookieJar()->cookiesForUrl(QUrl(QStringLiteral("https://apple.com/")));
            QVERIFY(appleJar.isEmpty());
            const QList<QNetworkCookie> orbiJar =
                nam.cookieJar()->cookiesForUrl(QUrl(QStringLiteral("https://orbi.kr/")));
            QCOMPARE(orbiJar.size(), 1);
            QCOMPARE(orbiJar[0].name(), QByteArray("orbi_session"));
        }
    }

    void timeline_limitFallbackDedupeAuthorFilterAnd429Retry()
    {
        int pageCalls = 0;
        MockNetworkAccessManager nam([&](const RecordedRequest &rec) -> MockResponse {
            const QString url = rec.request.url().toString();
            ++pageCalls;
            // First call has &limit=30 -> simulate refusal so fetcher drops limit once
            if (url.contains(QStringLiteral("limit=30"))) {
                return {400, R"({"success":false})", {}, QNetworkReply::NoError, {}};
            }
            // Second call (offset=0 without limit) -> simulate transient 429 once
            if (url.endsWith(QStringLiteral("offset=0")) && pageCalls == 2) {
                return {429, {}, {}, QNetworkReply::NoError, {}};
            }
            if (url.endsWith(QStringLiteral("offset=0"))) {
                return {200,
                        R"({
                            "success": true,
                            "data": {
                                "offset": 20,
                                "posts": [
                                    {"url": "/00079186801/first?q=1", "title": "첫 글", "created_at": "2026-08-18T10:00:00", "author": {"imin": 777}},
                                    {"url": "/00079186802/other", "title": "남의 글", "created_at": "2026-08-18T10:01:00", "author": {"imin": 999}}
                                ]
                            }
                        })",
                        {}, QNetworkReply::NoError, {}};
            }
            if (url.endsWith(QStringLiteral("offset=20"))) {
                return {200,
                        R"({
                            "success": true,
                            "data": {
                                "offset": 20,
                                "posts": [
                                    {"url": "/00079186801/first", "title": "중복 글", "created_at": "2026-08-18T10:00:00", "author": {"imin": 777}},
                                    {"url": "/00079186803/second", "title": "둘째 글", "created_at": "2026-08-18T11:00:00", "author": {"imin": 777}}
                                ]
                            }
                        })",
                        {}, QNetworkReply::NoError, {}};
            }
            return {404, {}, {}, QNetworkReply::NoError, {}};
        });

        OrbiClient client(&nam);
        client.setAuthenticatedForTesting(QStringLiteral("777"));

        TimelineFetcher fetcher;
        QSignalSpy doneSpy(&fetcher, &TimelineFetcher::finished);
        fetcher.start(&client, 300, false, /*paceOverrideMs=*/1, {}, /*rateLimitSecondMs=*/1);

        QVERIFY(doneSpy.wait(2000));
        const auto args = doneSpy.takeFirst();
        const auto posts = args.at(0).value<QVector<Post>>();
        const bool stopped = args.at(1).toBool();

        QVERIFY(!stopped);
        QCOMPARE(posts.size(), 2);
        QCOMPARE(posts[0].id, QStringLiteral("00079186801"));
        QCOMPARE(posts[0].url, QStringLiteral("https://orbi.kr/00079186801/first"));
        QCOMPARE(posts[0].createdAt, QStringLiteral("2026-08-18 10:00:00"));
        QCOMPARE(posts[1].id, QStringLiteral("00079186803"));
    }

    void deleter_dryRunSendsNoHttpRequests()
    {
        MockNetworkAccessManager nam([](const RecordedRequest &) -> MockResponse {
            return {500, {}, {}, QNetworkReply::NoError, {}};
        });
        OrbiClient client(&nam);

        const QVector<Post> rows = {
            {QStringLiteral("00079187183"), QStringLiteral("제목"), QStringLiteral("https://orbi.kr/00079187183"), {}},
        };

        BatchDeleter deleter;
        QSignalSpy doneSpy(&deleter, &BatchDeleter::finished);
        deleter.start(&client, rows, /*dryRun=*/true);
        QVERIFY(doneSpy.wait(1000));

        const auto summary = doneSpy.takeFirst().at(0).value<BatchSummary>();
        QCOMPARE(summary.dryRun, 1);
        QCOMPARE(summary.deleted, 0);
        QCOMPARE(nam.recorded.size(), 0);
    }

    void deleter_handles404SkipAnd429RetryAnd302Abort()
    {
        int post2Attempts = 0;
        MockNetworkAccessManager nam([&](const RecordedRequest &rec) -> MockResponse {
            // Ensure ManualRedirectPolicy is enforced on every delete POST
            const auto policy = rec.request.attribute(QNetworkRequest::RedirectPolicyAttribute).toInt();
            Q_ASSERT(policy == QNetworkRequest::ManualRedirectPolicy);

            const QString url = rec.request.url().toString();
            if (url.endsWith(QStringLiteral("/delete/10000001"))) {
                return {404, R"({"message":"이미 삭제됨"})", {}, QNetworkReply::NoError, {}};
            }
            if (url.endsWith(QStringLiteral("/delete/10000002"))) {
                ++post2Attempts;
                if (post2Attempts == 1) {
                    return {429, {}, {{"Retry-After", "1"}}, QNetworkReply::NoError, {}};
                }
                return {200, R"({"success":true})", {}, QNetworkReply::NoError, {}};
            }
            // Remaining rows return 302 (session expired) -> batch aborts on the first one
            return {302, {}, {{"Location", "https://login.orbi.kr/login"}}, QNetworkReply::NoError, {}};
        });

        OrbiClient client(&nam);
        client.setAuthenticatedForTesting(QStringLiteral("777"));

        const QVector<Post> rows = {
            {QStringLiteral("00010000001"), QStringLiteral("p1"), {}, {}},
            {QStringLiteral("00010000002"), QStringLiteral("p2"), {}, {}},
            {QStringLiteral("00010000003"), QStringLiteral("p3"), {}, {}},
            {QStringLiteral("00010000004"), QStringLiteral("p4"), {}, {}},
            {QStringLiteral("00010000005"), QStringLiteral("p5"), {}, {}},
            {QStringLiteral("00010000006"), QStringLiteral("p6"), {}, {}},
        };

        BatchDeleter deleter;
        QSignalSpy doneSpy(&deleter, &BatchDeleter::finished);
        QSignalSpy rowSpy(&deleter, &BatchDeleter::rowDone);

        deleter.start(
            &client,
            rows,
            /*dryRun=*/false,
            /*cooldownSec=*/5,
            /*safeMode=*/false,
            /*cooldownTickMs=*/5,
            /*paceOverrideMs=*/1);

        QVERIFY(doneSpy.wait(3000));
        const auto summary = doneSpy.takeFirst().at(0).value<BatchSummary>();

        QCOMPARE(post2Attempts, 2);
        QCOMPARE(summary.skipped, 1);  // p1 (404)
        QCOMPARE(summary.deleted, 1);  // p2 (retried after 429 -> 200)
        QCOMPARE(summary.failed, 1);   // p3 (302 -> session expired)
        QVERIFY(summary.sessionExpired);
        QVERIFY(summary.aborted);      // p4..p6 never sent
        QCOMPARE(rowSpy.count(), 3);
        QCOMPARE(nam.recorded.size(), 4); // p1, p2 x2, p3
    }

    void deleter_hardBlocksLockedPostFromHttpDelete()
    {
        MockNetworkAccessManager nam([](const RecordedRequest &) -> MockResponse {
            return {200, R"({"success":true})", {}, QNetworkReply::NoError, {}};
        });
        OrbiClient client(&nam);
        client.setAuthenticatedForTesting(QStringLiteral("777"));

        const QVector<Post> rows = {
            {QStringLiteral("00080577654"), QStringLiteral("잠금 글"), {}, {}},
            {QStringLiteral("00080577655"), QStringLiteral("삭제 글"), {}, {}},
        };

        BatchDeleter deleter;
        QSignalSpy doneSpy(&deleter, &BatchDeleter::finished);

        // Pass padded ID into lockedIds — deleter normalizes it and skips HTTP POST completely
        deleter.start(
            &client,
            rows,
            /*dryRun=*/false,
            /*cooldownSec=*/5,
            /*safeMode=*/false,
            /*cooldownTickMs=*/5,
            /*paceOverrideMs=*/1,
            /*lockedIds=*/{QStringLiteral("00080577654")});

        QVERIFY(doneSpy.wait(2000));
        const auto summary = doneSpy.takeFirst().at(0).value<BatchSummary>();
        QCOMPARE(summary.skipped, 1);
        QCOMPARE(summary.deleted, 1);
        // Only the unlocked post should ever hit the network
        QCOMPARE(nam.recorded.size(), 1);
        QVERIFY(nam.recorded[0].request.url().toString().endsWith(QStringLiteral("/delete/80577655")));
    }

    void timeline_walksPastLockedPostsWhenLimitExcludesLocked()
    {
        MockNetworkAccessManager nam([](const RecordedRequest &rec) -> MockResponse {
            const QString url = rec.request.url().toString();
            if (url.contains(QStringLiteral("offset=0"))) {
                return {200,
                        R"({
                            "success": true,
                            "data": {
                                "offset": 2,
                                "posts": [
                                    {"url": "/00080000001/locked1", "title": "잠김1", "created_at": "2026-08-18T10:00:00", "author": {"imin": 777}},
                                    {"url": "/00080000002/locked2", "title": "잠김2", "created_at": "2026-08-18T10:01:00", "author": {"imin": 777}}
                                ]
                            }
                        })",
                        {}, QNetworkReply::NoError, {}};
            }
            if (url.contains(QStringLiteral("offset=2"))) {
                return {200,
                        R"({
                            "success": true,
                            "data": {
                                "offset": 4,
                                "posts": [
                                    {"url": "/00080000003/free1", "title": "일반1", "created_at": "2026-08-18T10:02:00", "author": {"imin": 777}},
                                    {"url": "/00080000004/free2", "title": "일반2", "created_at": "2026-08-18T10:03:00", "author": {"imin": 777}}
                                ]
                            }
                        })",
                        {}, QNetworkReply::NoError, {}};
            }
            return {200, R"({"success":true,"data":{"offset":4,"posts":[]}})", {}, QNetworkReply::NoError, {}};
        });

        OrbiClient client(&nam);
        client.setAuthenticatedForTesting(QStringLiteral("777"));

        TimelineFetcher fetcher;
        QSignalSpy doneSpy(&fetcher, &TimelineFetcher::finished);
        // Limit is 2 unlocked posts; page 1 has 2 locked posts, so it must walk to page 2
        fetcher.start(
            &client,
            /*limit=*/2,
            /*safeMode=*/true,
            /*paceOverrideMs=*/1,
            /*lockedIdsToExcludeFromLimit=*/{QStringLiteral("80000001"), QStringLiteral("80000002")});

        QVERIFY(doneSpy.wait(2000));
        const auto posts = doneSpy.takeFirst().at(0).value<QVector<Post>>();
        QCOMPARE(posts.size(), 4);
        QCOMPARE(posts[2].id, QStringLiteral("00080000003"));
        QCOMPARE(posts[3].id, QStringLiteral("00080000004"));
    }

    void timeline_otherAuthorsDoNotCountTowardLimit()
    {
        MockNetworkAccessManager nam([](const RecordedRequest &rec) -> MockResponse {
            const QString url = rec.request.url().toString();
            if (url.contains(QStringLiteral("offset=0"))) {
                return {200,
                        R"({"success": true, "data": {"offset": 2, "posts": [
                            {"url": "/00081000001/mine", "title": "내 글", "author": {"imin": 777}},
                            {"url": "/00081000002/other", "title": "남의 글", "author": {"imin": 999}}
                        ]}})",
                        {}, QNetworkReply::NoError, {}};
            }
            return {200,
                    R"({"success": true, "data": {"offset": 4, "posts": [
                        {"url": "/00081000003/mine2", "title": "내 글2", "author": {"imin": 777}}
                    ]}})",
                    {}, QNetworkReply::NoError, {}};
        });

        OrbiClient client(&nam);
        client.setAuthenticatedForTesting(QStringLiteral("777"));

        TimelineFetcher fetcher;
        QSignalSpy doneSpy(&fetcher, &TimelineFetcher::finished);
        fetcher.start(&client, /*limit=*/2, /*safeMode=*/true, /*paceOverrideMs=*/1);

        QVERIFY(doneSpy.wait(2000));
        const auto posts = doneSpy.takeFirst().at(0).value<QVector<Post>>();
        QCOMPARE(posts.size(), 2);
        QCOMPARE(posts[0].id, QStringLiteral("00081000001"));
        QCOMPARE(posts[1].id, QStringLiteral("00081000003"));
    }

    void timeline_redirectToLoginReportsSessionExpired()
    {
        MockNetworkAccessManager nam([](const RecordedRequest &) -> MockResponse {
            MockResponse r{200, "<html>login</html>", {}, QNetworkReply::NoError, {}};
            r.finalUrl = QUrl(QStringLiteral("https://login.orbi.kr/login?url=x"));
            return r;
        });
        OrbiClient client(&nam);
        client.setAuthenticatedForTesting(QStringLiteral("777"));

        TimelineFetcher fetcher;
        QSignalSpy expiredSpy(&fetcher, &TimelineFetcher::sessionExpired);
        QSignalSpy failSpy(&fetcher, &TimelineFetcher::failed);
        fetcher.start(&client, 300, false, /*paceOverrideMs=*/1);

        QVERIFY(failSpy.wait(2000));
        QCOMPARE(expiredSpy.count(), 1);
        QCOMPARE(nam.recorded.size(), 1); // no pointless limit-fallback retry
        QVERIFY(failSpy.takeFirst().at(0).toString().contains(QStringLiteral("세션")));
    }

    void timeline_429HonoursRetryAfter()
    {
        int calls = 0;
        MockNetworkAccessManager nam([&](const RecordedRequest &) -> MockResponse {
            if (++calls == 1) {
                return {429, {}, {{"Retry-After", "30"}}, QNetworkReply::NoError, {}};
            }
            return {200,
                    R"({"success": true, "data": {"offset": null, "posts": [
                        {"url": "/00082000001/a", "title": "a", "author": {"imin": 777}}
                    ]}})",
                    {}, QNetworkReply::NoError, {}};
        });

        OrbiClient client(&nam);
        client.setAuthenticatedForTesting(QStringLiteral("777"));

        TimelineFetcher fetcher;
        QSignalSpy doneSpy(&fetcher, &TimelineFetcher::finished);
        QElapsedTimer elapsed;
        elapsed.start();
        // safe mode = fixed pacer, which used to retry 429s with no extra wait
        fetcher.start(&client, 300, /*safeMode=*/true, /*paceOverrideMs=*/1, {}, /*rateLimitSecondMs=*/10);

        QVERIFY(doneSpy.wait(3000));
        QCOMPARE(calls, 2);
        // Retry-After 30 "seconds" x 10ms; the no-header fallback would be only 50ms
        QVERIFY2(elapsed.elapsed() >= 250, qPrintable(QString::number(elapsed.elapsed())));
    }
};

QTEST_GUILESS_MAIN(TestNetworkFlows)
#include "test_network_flows.moc"

