#include "core/Config.h"
#include "core/Selectors.h"

#include <QDateTime>
#include <QTimeZone>
#include <QtTest>

using namespace orbi;

class TestSelectors : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void postIdFromUrl_cases()
    {
        QCOMPARE(selectors::postIdFromUrl(u"/00079186801/some-title").value_or(QString()), QStringLiteral("00079186801"));
        QCOMPARE(selectors::postIdFromUrl(u"https://orbi.kr/00079186801?q=abc").value_or(QString()), QStringLiteral("00079186801"));
        QCOMPARE(selectors::postIdFromUrl(u"/12345678").value_or(QString()), QStringLiteral("12345678"));
        QVERIFY(!selectors::postIdFromUrl(u"/1234567").has_value());
        QVERIFY(!selectors::postIdFromUrl(u"/login").has_value());
    }

    void unpadded_cases()
    {
        QCOMPARE(selectors::unpadded(QStringLiteral("00079187183")), QStringLiteral("79187183"));
        QCOMPARE(selectors::unpadded(QStringLiteral("79187183")), QStringLiteral("79187183"));
        QCOMPARE(selectors::unpadded(QStringLiteral("0000")), QStringLiteral("0"));
    }

    void urlAndDateNormalization()
    {
        QCOMPARE(
            selectors::canonicalPostUrl(QStringLiteral("/00079186801/hello?type=imin&q=1#top")),
            QStringLiteral("https://orbi.kr/00079186801/hello"));
        QCOMPARE(
            selectors::formatCreatedAt(QStringLiteral("2026-08-18T22:43:04")),
            QStringLiteral("2026-08-18 22:43:04"));
        QCOMPARE(
            selectors::deletePostUrl(QStringLiteral("00079187183")),
            QStringLiteral("https://orbi.kr/delete/79187183"));
        QCOMPARE(
            selectors::timelineUrl(QStringLiteral("42"), 10, 30),
            QStringLiteral("https://orbi.kr/api/v1/user/42/timeline?offset=10&limit=30"));
        QCOMPARE(
            selectors::timelineUrl(QStringLiteral("42"), 10, std::nullopt),
            QStringLiteral("https://orbi.kr/api/v1/user/42/timeline?offset=10"));
    }

    void extractOwnUserId_primaryAndFallback()
    {
        const QString gtmHtml = QStringLiteral("<script>dataLayer.push({ user_id: '987654' });</script>");
        QCOMPARE(selectors::extractOwnUserId(gtmHtml).value_or(QString()), QStringLiteral("987654"));

        const QString fallbackHtml = QStringLiteral(
            R"(<div class="sidebar member-box"><a imin="123456" class="user nickname" href="/profile">me</a></div>)");
        QCOMPARE(selectors::extractOwnUserId(fallbackHtml).value_or(QString()), QStringLiteral("123456"));

        const QString loggedOutHtml = QStringLiteral(R"(<div class="guest">please login</div>)");
        QVERIFY(!selectors::extractOwnUserId(loggedOutHtml).has_value());

        QCOMPARE(
            selectors::extractProfileIdFromUrl(u"https://orbi.kr/profile/777888?tab=posts").value_or(QString()),
            QStringLiteral("777888"));
        QVERIFY(!selectors::extractProfileIdFromUrl(u"https://login.orbi.kr/login").has_value());

        const QString canonicalHtml = QStringLiteral(
            "<head><link rel=\"canonical\" href=\"https://orbi.kr/profile/424242\"></head>");
        QCOMPARE(
            selectors::extractCanonicalProfileId(canonicalHtml).value_or(QString()),
            QStringLiteral("424242"));

        const QString reversedAttrHtml = QStringLiteral(
            "<head><link href=\"https://orbi.kr/profile/616161\" rel=\"canonical\"></head>");
        QCOMPARE(
            selectors::extractCanonicalProfileId(reversedAttrHtml).value_or(QString()),
            QStringLiteral("616161"));

        const QString ogUrlHtml = QStringLiteral(
            "<head><meta property=\"og:url\" content=\"https://orbi.kr/profile/515151\" /></head>");
        QCOMPARE(
            selectors::extractCanonicalProfileId(ogUrlHtml).value_or(QString()),
            QStringLiteral("515151"));
    }

    void parseRetryAfter_numericAndHttpDate()
    {
        const QDateTime now(QDate(2026, 8, 18), QTime(12, 0, 0), QTimeZone::utc());

        QCOMPARE(selectors::parseRetryAfterSeconds("42", now).value_or(-1), 42.0);
        // Clamped to [MIN_COOLDOWN_SEC, MAX_COOLDOWN_SEC]
        QCOMPARE(selectors::parseRetryAfterSeconds("0", now).value_or(-1),
                 static_cast<double>(config::kMinCooldownSec));
        QCOMPARE(selectors::parseRetryAfterSeconds("3600", now).value_or(-1),
                 static_cast<double>(config::kMaxCooldownSec));

        // RFC 9110 HTTP-date (+90 seconds)
        const auto fromDate = selectors::parseRetryAfterSeconds("Tue, 18 Aug 2026 12:01:30 GMT", now);
        QVERIFY(fromDate.has_value());
        QCOMPARE(qRound(*fromDate), 90);

        QVERIFY(!selectors::parseRetryAfterSeconds("", now).has_value());
        QVERIFY(!selectors::parseRetryAfterSeconds("not-a-date", now).has_value());
    }

    void normalizeAndParseLockIds()
    {
        QCOMPARE(selectors::normalizeLockId(u"00080577654").value_or(QString()), QStringLiteral("80577654"));
        QCOMPARE(selectors::normalizeLockId(u"80577654").value_or(QString()), QStringLiteral("80577654"));
        QCOMPARE(
            selectors::normalizeLockId(u"https://orbi.kr/00080577654/some-title?q=1").value_or(QString()),
            QStringLiteral("80577654"));
        QVERIFY(!selectors::normalizeLockId(u"0000").has_value());
        QVERIFY(!selectors::normalizeLockId(u"not-a-post").has_value());

        const QStringList parsed = selectors::parseLockIds(
            QStringLiteral("00080577654, 80577654 https://orbi.kr/00012345678/abc invalid"));
        QCOMPARE(parsed, QStringList({QStringLiteral("80577654"), QStringLiteral("12345678")}));
    }

    void extractLockIdsFromFile_csvJsonAndText()
    {
        // CSV as Exporter writes it: BOM, CRLF, quoted titles with commas/newlines
        // whose fragments look like ids. Only the id column may be read.
        const QByteArray csv = QByteArray("\xEF\xBB\xBF", 3)
            + "id,title,url,created_at\r\n"
              "00080577654,\"제목, 12345678\n87654321,가짜\",https://orbi.kr/00080577654/a,2026-01-01\r\n"
              "\"00080577655\",\"\"\"따옴표\"\"\",https://orbi.kr/00080577655/b,2026-01-02\r\n";
        QCOMPARE(selectors::extractLockIdsFromFile(csv, QStringLiteral("backup.CSV")),
                 (QStringList{QStringLiteral("80577654"), QStringLiteral("80577655")}));

        const QByteArray json = R"([{"id":"00080577654","url":"https://orbi.kr/00080577654/a"},"https://orbi.kr/00080577656/c"])";
        QCOMPARE(selectors::extractLockIdsFromFile(json, QStringLiteral("backup.json")),
                 (QStringList{QStringLiteral("80577654"), QStringLiteral("80577656")}));

        const QByteArray text = "80577654\nhttps://orbi.kr/00080577657/d, 80577654";
        QCOMPARE(selectors::extractLockIdsFromFile(text, QStringLiteral("locks.txt")),
                 (QStringList{QStringLiteral("80577654"), QStringLiteral("80577657")}));
    }
};

QTEST_GUILESS_MAIN(TestSelectors)
#include "test_selectors.moc"

