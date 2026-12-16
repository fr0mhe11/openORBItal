#include "OrbiClient.h"
#include "Config.h"
#include "Selectors.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QUrl>

namespace orbi {

namespace {

// application/x-www-form-urlencoded body. QUrlQuery leaves '+' (and literal
// "%xx") unescaped, which form decoders turn into ' ' / other bytes, so encode
// every key and value ourselves: only unreserved characters stay literal.
QByteArray formEncode(const QList<QPair<QString, QString>> &fields)
{
    QByteArray out;
    for (const auto &[key, value] : fields) {
        if (!out.isEmpty()) {
            out += '&';
        }
        out += QUrl::toPercentEncoding(key);
        out += '=';
        out += QUrl::toPercentEncoding(value);
    }
    return out;
}

} // namespace

OrbiClient::OrbiClient(QNetworkAccessManager *externalNam, QObject *parent)
    : QObject(parent)
{
    if (externalNam) {
        m_nam = externalNam;
        m_ownsNam = false;
    } else {
        m_nam = new QNetworkAccessManager(this);
        m_nam->setCookieJar(new QNetworkCookieJar(m_nam));
        m_ownsNam = true;
    }
}

void OrbiClient::resetSession()
{
    m_loggedIn = false;
    m_userId.clear();
    if (m_ownsNam && m_nam) {
        m_nam->setCookieJar(new QNetworkCookieJar(m_nam));
    }
}

void OrbiClient::setAuthenticatedForTesting(const QString &uid)
{
    m_loggedIn = true;
    m_userId = uid;
}

QNetworkRequest OrbiClient::makeGetRequest(const QUrl &url) const
{
    QNetworkRequest req(url);
    req.setRawHeader("User-Agent", config::kUserAgent);
    req.setRawHeader("Referer", config::kSite);
    req.setTransferTimeout(config::kHttpTimeoutMs);
    req.setAttribute(
        QNetworkRequest::RedirectPolicyAttribute,
        QNetworkRequest::NoLessSafeRedirectPolicy);
    return req;
}

QNetworkRequest OrbiClient::makeDeleteRequest(const QUrl &url) const
{
    QNetworkRequest req(url);
    req.setRawHeader("User-Agent", config::kUserAgent);
    req.setRawHeader("Referer", config::kSite);
    req.setRawHeader("X-Requested-With", "XMLHttpRequest");
    req.setTransferTimeout(config::kHttpTimeoutMs);
    // CRITICAL: Never follow redirects on destructive requests.
    // A 3xx redirect to the login page means the session expired.
    req.setAttribute(
        QNetworkRequest::RedirectPolicyAttribute,
        QNetworkRequest::ManualRedirectPolicy);
    return req;
}

void OrbiClient::login(const QString &userId, const QString &password)
{
    m_loggedIn = false;
    m_userId.clear();

    QNetworkRequest req(QUrl(QString::fromLatin1(config::kLoginPostUrl)));
    req.setRawHeader("User-Agent", config::kUserAgent);
    req.setRawHeader("X-Requested-With", "XMLHttpRequest");
    req.setRawHeader(
        "Referer",
        QByteArray(config::kLoginPostUrl) + "?url=https%3A//orbi.kr/");
    req.setHeader(QNetworkRequest::ContentTypeHeader,
                  QStringLiteral("application/x-www-form-urlencoded"));
    req.setTransferTimeout(config::kHttpTimeoutMs);
    req.setAttribute(
        QNetworkRequest::RedirectPolicyAttribute,
        QNetworkRequest::NoLessSafeRedirectPolicy);

    const QByteArray payload = formEncode({
        {QString::fromLatin1(selectors::kLoginFieldReturnUrl),
         QString::fromLatin1(config::kSite) + QLatin1Char('/')},
        {QString::fromLatin1(selectors::kLoginFieldId), userId},
        {QString::fromLatin1(selectors::kLoginFieldPassword), password},
    });
    QNetworkReply *reply = m_nam->post(req, payload);

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();

        const int httpStatus =
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();

        if (httpStatus == 0) {
            Q_EMIT loginFailed(QStringLiteral("로그인 요청 실패: %1").arg(reply->errorString()));
            return;
        }
        if (httpStatus >= 400) {
            Q_EMIT loginFailed(extractLoginError(httpStatus, body));
            return;
        }

        verifySession(/*fromWebLogin=*/false);
    });
}

bool OrbiClient::isOrbiCookieDomain(const QString &domain)
{
    QString host = domain.trimmed().toLower();
    while (host.startsWith(QLatin1Char('.'))) {
        host.remove(0, 1);
    }
    while (host.endsWith(QLatin1Char('.'))) {
        host.chop(1);
    }
    const QString target = QString::fromLatin1(config::kCookieDomain);
    return host == target || host.endsWith(QLatin1Char('.') + target);
}

QList<QNetworkCookie> OrbiClient::parseCookieHeader(
    const QString &cookieHeader,
    const QString &domain)
{
    QList<QNetworkCookie> out;
    if (cookieHeader.trimmed().isEmpty()) {
        return out;
    }

    const QString effectiveDomain = isOrbiCookieDomain(domain)
        ? domain.trimmed()
        : QStringLiteral(".orbi.kr");

    const QStringList parts = cookieHeader.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const qsizetype eq = part.indexOf(QLatin1Char('='));
        if (eq <= 0) {
            continue;
        }
        const QByteArray name = part.left(eq).trimmed().toLatin1();
        const QByteArray value = part.mid(eq + 1).trimmed().toLatin1();
        if (name.isEmpty()) {
            continue;
        }
        QNetworkCookie cookie(name, value);
        cookie.setDomain(effectiveDomain);
        cookie.setPath(QStringLiteral("/"));
        cookie.setSecure(true);
        cookie.setHttpOnly(true);
        out.append(cookie);
    }
    return out;
}

void OrbiClient::loginWithCookies(const QList<QNetworkCookie> &cookies)
{
    resetSession();

    int installed = 0;
    QNetworkCookieJar *jar = m_nam ? m_nam->cookieJar() : nullptr;
    if (jar) {
        for (QNetworkCookie cookie : cookies) {
            const QString domain = cookie.domain().trimmed();
            if (!isOrbiCookieDomain(domain)) {
                continue;
            }
            if (cookie.path().isEmpty()) {
                cookie.setPath(QStringLiteral("/"));
            }
            // Session-only in memory: clear persistence assumptions if already expired.
            if (cookie.expirationDate().isValid()
                && cookie.expirationDate() <= QDateTime::currentDateTimeUtc()) {
                continue;
            }
            if (jar->insertCookie(cookie)) {
                ++installed;
            }
        }
    }

    if (installed == 0) {
        Q_EMIT loginFailed(QStringLiteral(
            "orbi.kr 로그인 세션 쿠키를 찾지 못했습니다. 로그인을 완료한 뒤 다시 시도하세요."));
        return;
    }

    verifySession(/*fromWebLogin=*/true);
}

void OrbiClient::loginWithCookieHeader(const QString &cookieHeader)
{
    loginWithCookies(parseCookieHeader(cookieHeader));
}

void OrbiClient::verifySession(bool fromWebLogin)
{
    QNetworkReply *reply = m_nam->get(makeGetRequest(QUrl(QString::fromLatin1(config::kSite))));

    connect(reply, &QNetworkReply::finished, this, [this, reply, fromWebLogin]() {
        reply->deleteLater();

        const int httpStatus =
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();

        const QString defaultErr = fromWebLogin
            ? QStringLiteral("웹 로그인 세션을 확인하지 못했습니다. orbi.kr 로그인 완료 후 다시 눌러 주세요.")
            : QStringLiteral("로그인에 실패했습니다 (아이디/비밀번호 확인, 또는 캡차·2단계 인증).");

        if (httpStatus == 0 || httpStatus >= 400) {
            m_loggedIn = false;
            m_userId.clear();
            Q_EMIT loginFailed(httpStatus == 0
                ? QStringLiteral("orbi.kr 연결 실패: %1").arg(reply->errorString())
                : defaultErr + QStringLiteral(" (HTTP %1)").arg(httpStatus));
            return;
        }

        const auto uid = selectors::extractOwnUserId(QString::fromUtf8(body));
        if (uid.has_value()) {
            m_loggedIn = true;
            m_userId = *uid;
            Q_EMIT loggedIn(m_userId);
            return;
        }

        if (fromWebLogin) {
            verifyProfileFallback(true);
            return;
        }

        m_loggedIn = false;
        m_userId.clear();
        Q_EMIT loginFailed(defaultErr);
    });
}

void OrbiClient::verifyProfileFallback(bool fromWebLogin)
{
    QNetworkRequest req = makeGetRequest(QUrl(QString::fromLatin1(config::kProfileUrl)));
    req.setAttribute(
        QNetworkRequest::RedirectPolicyAttribute,
        QNetworkRequest::ManualRedirectPolicy);

    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, fromWebLogin]() {
        reply->deleteLater();

        const int httpStatus =
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();

        std::optional<QString> uid;
        if (httpStatus >= 300 && httpStatus < 400) {
            const QString location = QString::fromUtf8(reply->rawHeader("Location"));
            uid = selectors::extractProfileIdFromUrl(location);
        } else if (httpStatus >= 200 && httpStatus < 300) {
            const QString html = QString::fromUtf8(body);
            uid = selectors::extractCanonicalProfileId(html);
            if (!uid.has_value()) {
                uid = selectors::extractOwnUserId(html);
            }
        }

        if (uid.has_value()) {
            m_loggedIn = true;
            m_userId = *uid;
            Q_EMIT loggedIn(m_userId);
            return;
        }

        m_loggedIn = false;
        m_userId.clear();
        Q_EMIT loginFailed(
            fromWebLogin
                ? QStringLiteral("웹 로그인 세션을 확인하지 못했습니다. orbi.kr 로그인 완료 후 다시 눌러 주세요.")
                : QStringLiteral("로그인에 실패했습니다 (아이디/비밀번호 확인, 또는 캡차·2단계 인증)."));
    });
}

QString OrbiClient::extractLoginError(int httpStatus, const QByteArray &body)
{
    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (doc.isObject()) {
        const QString msg = doc.object().value(QStringLiteral("message")).toString();
        if (!msg.isEmpty()) {
            return msg;
        }
    }
    return QStringLiteral("로그인 실패 (HTTP %1)").arg(httpStatus);
}

} // namespace orbi

