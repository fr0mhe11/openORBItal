#pragma once

#include <QList>
#include <QNetworkAccessManager>
#include <QNetworkCookie>
#include <QNetworkCookieJar>
#include <QNetworkRequest>
#include <QObject>
#include <QString>
#include <QUrl>

namespace orbi {

// Owns the in-memory HTTP session (QNetworkAccessManager + QNetworkCookieJar).
// Credentials and cookies are never written to disk.
class OrbiClient : public QObject {
    Q_OBJECT
public:
    explicit OrbiClient(QNetworkAccessManager *externalNam = nullptr, QObject *parent = nullptr);

    [[nodiscard]] bool isLoggedIn() const { return m_loggedIn; }
    [[nodiscard]] QString userId() const { return m_userId; }
    [[nodiscard]] QNetworkAccessManager *networkManager() const { return m_nam; }

    // Async login: POST login form -> verify GET orbi.kr -> extract own user_id (imin).
    void login(const QString &userId, const QString &password);

    // Async login using session cookies captured from an embedded browser (social login / 2FA).
    // Only orbi.kr / *.orbi.kr cookies are accepted; third-party provider cookies are discarded.
    void loginWithCookies(const QList<QNetworkCookie> &cookies);
    void loginWithCookieHeader(const QString &cookieHeader);

    // Cookie helpers for embedded webview / Android CookieManager bridges.
    [[nodiscard]] static bool isOrbiCookieDomain(const QString &domain);
    [[nodiscard]] static QList<QNetworkCookie> parseCookieHeader(
        const QString &cookieHeader,
        const QString &domain = QStringLiteral(".orbi.kr"));

    // Explicitly reset session (clears cookies in memory).
    void resetSession();

    // Authenticated request builders.
    [[nodiscard]] QNetworkRequest makeGetRequest(const QUrl &url) const;
    [[nodiscard]] QNetworkRequest makeDeleteRequest(const QUrl &url) const;

    // Test/CLI helper when an already-authenticated session is injected.
    void setAuthenticatedForTesting(const QString &uid);

Q_SIGNALS:
    void loggedIn(const QString &userId);
    void loginFailed(const QString &message);

private:
    void verifySession(bool fromWebLogin = false);
    void verifyProfileFallback(bool fromWebLogin);
    static QString extractLoginError(int httpStatus, const QByteArray &body);

    QNetworkAccessManager *m_nam = nullptr;
    bool m_ownsNam = false;
    bool m_loggedIn = false;
    QString m_userId;
};

} // namespace orbi

