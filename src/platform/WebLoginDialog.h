#pragma once

#include <QDialog>
#include <QList>
#include <QMap>
#include <QNetworkCookie>
#include <QString>
#include <QUrl>

#include <tuple>

class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QWebEnginePage;
class QWebEngineProfile;
class QWebEngineView;

namespace orbi {

// Off-the-record Qt WebEngine dialog for official orbi.kr web/social login on desktop.
// Captures only orbi.kr / *.orbi.kr cookies in memory and wipes browser state on close.
class WebLoginDialog : public QDialog {
    Q_OBJECT
public:
    explicit WebLoginDialog(const QUrl &entryUrl, QWidget *parent = nullptr);
    ~WebLoginDialog() override;

Q_SIGNALS:
    void cookiesCaptured(const QList<QNetworkCookie> &cookies);
    void loginCancelled();

protected:
    void done(int result) override;

private:
    using CookieKey = std::tuple<QString, QString, QByteArray>;

    QWebEngineView *createBrowserView(bool isPopup);
    void configurePage(QWebEnginePage *page);
    void attachViewSignals(QWebEngineView *view, QWebEnginePage *page, bool isPopup);
    QWebEngineView *activeView() const;
    QWebEnginePage *activePage() const;

    void onCookieAdded(const QNetworkCookie &cookie);
    void onCookieRemoved(const QNetworkCookie &cookie);
    void onActiveUrlChanged(const QUrl &url);
    void onDoneClicked();
    void onBackClicked();
    void closePopupView(QWebEngineView *popupView);

    [[nodiscard]] bool isOnOrbiSitePage() const;
    void updateNavigationUi();
    void disposeBrowser();
    static QString displayUrl(const QUrl &url);

    QUrl m_entryUrl;
    QWebEngineProfile *m_profile = nullptr;
    QStackedWidget *m_stack = nullptr;
    QWebEngineView *m_mainView = nullptr;
    QList<QWebEngineView *> m_views;

    QPushButton *m_backBtn = nullptr;
    QLineEdit *m_addressBar = nullptr;
    QLabel *m_statusLabel = nullptr;
    QPushButton *m_doneBtn = nullptr;

    QMap<CookieKey, QNetworkCookie> m_cookies;
    bool m_disposed = false;
    bool m_emittedResult = false;
    bool m_crashReloaded = false;
};

} // namespace orbi

