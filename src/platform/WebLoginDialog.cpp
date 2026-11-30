#include "WebLoginDialog.h"
#include "core/Config.h"
#include "core/OrbiClient.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QWebEngineCertificateError>
#include <QWebEngineCookieStore>
#include <QWebEngineDownloadRequest>
#include <QWebEngineFileSystemAccessRequest>
#include <QWebEngineHistory>
#include <QWebEngineNewWindowRequest>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineRegisterProtocolHandlerRequest>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
#include <QWebEngineSettings>
#include <QWebEngineView>
#include <QtGlobal>

#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
#include <QWebEngineDesktopMediaRequest>
#include <QWebEngineWebAuthUxRequest>
#endif
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
#include <QWebEnginePermission>
#endif

#include <QDebug>
#include <functional>

namespace orbi {

namespace {

const QString kTextGuide = QStringLiteral(
    "로그인을 마치고 orbi.kr 화면이 열리면 오른쪽 아래 [세션 적용] 버튼을 누르세요.");
const QString kTextGoogleWarning = QStringLiteral(
    "Google 계정은 정책상 내장 브라우저 로그인이 제한될 수 있습니다. 진행되지 않으면 다른 계정이나 로그인 수단을 이용해 주세요.");
const QString kTextFacebookWarning = QStringLiteral(
    "Facebook 계정은 내장 브라우저 로그인이 제한될 수 있습니다. 진행되지 않으면 다른 로그인 수단을 이용해 주세요.");
const QString kTextExternalSchemeBlocked = QStringLiteral(
    "외부 앱 전환은 허용되지 않습니다. 현재 창에서 웹 계정으로 직접 로그인해 주세요.");
const QString kTextNoSession = QStringLiteral(
    "orbi.kr 세션 쿠키가 아직 확인되지 않았습니다. 로그인 완료 후 다시 시도해 주세요.");
const QString kTextCertError = QStringLiteral(
    "TLS 인증서 검증에 실패해 연결을 중단했습니다.");
const QString kTextCrash = QStringLiteral(
    "웹 렌더러가 비정상 종료되어 로그인 화면을 새로 불러옵니다.");

class RestrictedLoginPage final : public QWebEnginePage {
public:
    explicit RestrictedLoginPage(
        QWebEngineProfile *profile,
        std::function<void(const QString &)> onExternalSchemeBlocked,
        QObject *parent = nullptr)
        : QWebEnginePage(profile, parent)
        , m_onExternalSchemeBlocked(std::move(onExternalSchemeBlocked))
    {}

protected:
    bool acceptNavigationRequest(
        const QUrl &url,
        NavigationType type,
        bool isMainFrame) override
    {
        Q_UNUSED(type);
        const QString scheme = url.scheme().toLower();
        if (scheme == QLatin1String("https")) {
            return true;
        }
        if (!isMainFrame
            && (scheme == QLatin1String("about")
                || scheme == QLatin1String("data")
                || scheme == QLatin1String("blob"))) {
            return true;
        }
        if (isMainFrame && url.toString() == QLatin1String("about:blank")) {
            return true;
        }
        // Block file:, http:, kakaotalk:, naversearchapp:, intent:, fb:, etc.
        if (qEnvironmentVariableIsSet("OPENORBITAL_DEBUG_WEBLOGIN")) {
            qWarning() << "[WebLogin] blocked navigation:" << url.scheme() << url.host();
        }
        if (isMainFrame && m_onExternalSchemeBlocked && !scheme.isEmpty()
            && scheme != QLatin1String("http") && scheme != QLatin1String("file")) {
            m_onExternalSchemeBlocked(scheme);
        }
        return false;
    }

    void javaScriptConsoleMessage(
        JavaScriptConsoleMessageLevel level,
        const QString &message,
        int lineNumber,
        const QString &sourceID) override
    {
        if (qEnvironmentVariableIsSet("OPENORBITAL_DEBUG_WEBLOGIN")) {
            qWarning() << "[WebLogin JS" << level << "]" << sourceID << ":" << lineNumber << message;
        }
    }

    QStringList chooseFiles(
        FileSelectionMode mode,
        const QStringList &oldFiles,
        const QStringList &acceptedMimeTypes) override
    {
        Q_UNUSED(mode);
        Q_UNUSED(oldFiles);
        Q_UNUSED(acceptedMimeTypes);
        return {};
    }

private:
    std::function<void(const QString &)> m_onExternalSchemeBlocked;
};

} // namespace

WebLoginDialog::WebLoginDialog(const QUrl &entryUrl, QWidget *parent)
    : QDialog(parent)
    , m_entryUrl(entryUrl)
{
    setWindowTitle(QStringLiteral("openORBItal — 웹 로그인"));
    setWindowModality(Qt::ApplicationModal);
    setAttribute(Qt::WA_DeleteOnClose, true);
    setMinimumSize(420, 580);
    resize(560, 760);

    // Unnamed profile => strictly off-the-record (in-memory only, zero disk persistence).
    m_profile = new QWebEngineProfile(this);
    m_profile->setHttpCacheType(QWebEngineProfile::MemoryHttpCache);
    m_profile->setPersistentCookiesPolicy(QWebEngineProfile::NoPersistentCookies);
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    m_profile->setPersistentPermissionsPolicy(
        QWebEngineProfile::PersistentPermissionsPolicy::AskEveryTime);
#endif
    m_profile->setSpellCheckEnabled(false);
    m_profile->setPushServiceEnabled(false);
    m_profile->setHttpAcceptLanguage(QStringLiteral("ko-KR,ko;q=0.9,en-US;q=0.8,en;q=0.7"));

    // Work around Linux QtWebEngine (Chromium 140) bug where WebAuthn capability queries
    // (PublicKeyCredential.getClientCapabilities / isConditionalMediationAvailable) hang
    // indefinitely across OAuth providers (Apple, Naver, Kakao, Google, Facebook).
    // Does not inspect DOM or credentials; only settles Passkey capability checks to false
    // so every provider immediately falls back to password / 2FA / QR login.
    {
        QWebEngineScript webAuthnFix;
        webAuthnFix.setName(QStringLiteral("openorbital-webauthn-fallback"));
        webAuthnFix.setInjectionPoint(QWebEngineScript::DocumentCreation);
        webAuthnFix.setWorldId(QWebEngineScript::MainWorld);
        webAuthnFix.setRunsOnSubFrames(true);
        webAuthnFix.setSourceCode(QStringLiteral(R"JS(
(function() {
  try {
    if (window.PublicKeyCredential) {
      Object.defineProperty(PublicKeyCredential, 'isUserVerifyingPlatformAuthenticatorAvailable', {
        value: function() { return Promise.resolve(false); },
        configurable: true
      });
      Object.defineProperty(PublicKeyCredential, 'isConditionalMediationAvailable', {
        value: function() { return Promise.resolve(false); },
        configurable: true
      });
      if (typeof PublicKeyCredential.getClientCapabilities === 'function') {
        Object.defineProperty(PublicKeyCredential, 'getClientCapabilities', {
          value: function() {
            return Promise.resolve({
              conditionalCreate: false,
              conditionalGet: false,
              hybridTransport: false,
              passkeyPlatformAuthenticator: false,
              relatedOrigins: false,
              userVerifyingPlatformAuthenticator: false
            });
          },
          configurable: true
        });
      }
    }
    if (navigator.credentials && typeof navigator.credentials.get === 'function') {
      var origGet = navigator.credentials.get.bind(navigator.credentials);
      Object.defineProperty(navigator.credentials, 'get', {
        value: function(options) {
          if (options && options.publicKey) {
            return Promise.reject(new DOMException('Passkey unavailable in embedded login', 'NotAllowedError'));
          }
          return origGet(options);
        },
        configurable: true
      });
    }
  } catch (_) {}
})();
)JS"));
        m_profile->scripts()->insert(webAuthnFix);
    }

    connect(m_profile, &QWebEngineProfile::downloadRequested, this, [](QWebEngineDownloadRequest *item) {
        if (item) {
            item->cancel();
        }
    });

    if (QWebEngineCookieStore *store = m_profile->cookieStore()) {
        connect(store, &QWebEngineCookieStore::cookieAdded, this, &WebLoginDialog::onCookieAdded);
        connect(store, &QWebEngineCookieStore::cookieRemoved, this, &WebLoginDialog::onCookieRemoved);
    }

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(8);

    // Top toolbar: back, reload, and read-only origin/path indicator
    auto *topRow = new QHBoxLayout();
    m_backBtn = new QPushButton(QStringLiteral("←"), this);
    m_backBtn->setAutoDefault(false);
    m_backBtn->setFixedWidth(34);
    m_backBtn->setToolTip(QStringLiteral("이전 페이지"));
    m_backBtn->setEnabled(false);
    connect(m_backBtn, &QPushButton::clicked, this, &WebLoginDialog::onBackClicked);

    auto *reloadBtn = new QPushButton(QStringLiteral("↻"), this);
    reloadBtn->setAutoDefault(false);
    reloadBtn->setFixedWidth(34);
    reloadBtn->setToolTip(QStringLiteral("새로고침"));
    connect(reloadBtn, &QPushButton::clicked, this, [this]() {
        if (QWebEngineView *view = activeView()) {
            view->reload();
        }
    });

    m_addressBar = new QLineEdit(this);
    m_addressBar->setReadOnly(true);
    m_addressBar->setFocusPolicy(Qt::ClickFocus);
    m_addressBar->setPlaceholderText(QStringLiteral("https://"));

    topRow->addWidget(m_backBtn);
    topRow->addWidget(reloadBtn);
    topRow->addWidget(m_addressBar, 1);
    layout->addLayout(topRow);

    // Stacked WebEngine views (main page + optional OAuth popup page)
    m_stack = new QStackedWidget(this);
    layout->addWidget(m_stack, 1);

    // Bottom status bar + explicit [세션 적용] & [닫기] actions
    auto *bottomRow = new QHBoxLayout();
    m_statusLabel = new QLabel(kTextGuide, this);
    m_statusLabel->setWordWrap(true);

    m_doneBtn = new QPushButton(QStringLiteral("세션 적용"), this);
    m_doneBtn->setAutoDefault(false);
    m_doneBtn->setVisible(false);
    connect(m_doneBtn, &QPushButton::clicked, this, &WebLoginDialog::onDoneClicked);

    auto *cancelBtn = new QPushButton(QStringLiteral("닫기"), this);
    cancelBtn->setAutoDefault(false);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);

    bottomRow->addWidget(m_statusLabel, 1);
    bottomRow->addWidget(m_doneBtn);
    bottomRow->addWidget(cancelBtn);
    layout->addLayout(bottomRow);

    m_mainView = createBrowserView(/*isPopup=*/false);
    m_stack->addWidget(m_mainView);
    m_stack->setCurrentWidget(m_mainView);

    m_mainView->load(m_entryUrl);
}

WebLoginDialog::~WebLoginDialog()
{
    disposeBrowser();
}

QWebEngineView *WebLoginDialog::createBrowserView(bool isPopup)
{
    auto *view = new QWebEngineView(m_stack);
    view->setContextMenuPolicy(Qt::NoContextMenu);

    auto *page = new RestrictedLoginPage(
        m_profile,
        [this](const QString &) {
            if (!m_disposed && m_statusLabel) {
                m_statusLabel->setText(kTextExternalSchemeBlocked);
            }
        },
        view);
    configurePage(page);
    view->setPage(page);
    attachViewSignals(view, page, isPopup);

    m_views.append(view);
    return view;
}

void WebLoginDialog::configurePage(QWebEnginePage *page)
{
    QWebEngineSettings *settings = page->settings();

    // Required by OAuth/social login pages (in-memory only via off-the-record profile)
    settings->setAttribute(QWebEngineSettings::JavascriptEnabled, true);
    settings->setAttribute(QWebEngineSettings::LocalStorageEnabled, true);
    settings->setAttribute(QWebEngineSettings::JavascriptCanOpenWindows, true);

    // Lock down unused browser capabilities
    const QWebEngineSettings::WebAttribute disabledAttrs[] = {
        QWebEngineSettings::AllowRunningInsecureContent,
        QWebEngineSettings::DnsPrefetchEnabled,
        QWebEngineSettings::FullScreenSupportEnabled,
        QWebEngineSettings::HyperlinkAuditingEnabled,
        QWebEngineSettings::JavascriptCanAccessClipboard,
        QWebEngineSettings::JavascriptCanPaste,
        QWebEngineSettings::LocalContentCanAccessFileUrls,
        QWebEngineSettings::LocalContentCanAccessRemoteUrls,
        QWebEngineSettings::NavigateOnDropEnabled,
        QWebEngineSettings::PdfViewerEnabled,
        QWebEngineSettings::PluginsEnabled,
        QWebEngineSettings::ScreenCaptureEnabled,
    };
    for (QWebEngineSettings::WebAttribute attr : disabledAttrs) {
        settings->setAttribute(attr, false);
    }
    settings->setAttribute(QWebEngineSettings::WebRTCPublicInterfacesOnly, true);
}

void WebLoginDialog::attachViewSignals(QWebEngineView *view, QWebEnginePage *page, bool isPopup)
{
    connect(page, &QWebEnginePage::urlChanged, this, [this, view](const QUrl &url) {
        if (view == activeView()) {
            onActiveUrlChanged(url);
        }
    });

    connect(page, &QWebEnginePage::loadFinished, this, [this, view](bool) {
        if (view == activeView()) {
            updateNavigationUi();
        }
    });

    connect(page, &QWebEnginePage::certificateError, this, [this](QWebEngineCertificateError error) {
        error.rejectCertificate();
        m_statusLabel->setText(kTextCertError);
    });

    connect(page, &QWebEnginePage::newWindowRequested, this, [this](QWebEngineNewWindowRequest &request) {
        if (m_disposed || !m_profile) {
            return;
        }
        // Host OAuth popups (Apple/Kakao/Naver) in a stacked child view sharing the same
        // off-the-record profile so both window.opener popups and redirects work cleanly.
        QWebEngineView *popupView = createBrowserView(/*isPopup=*/true);
        m_stack->addWidget(popupView);
        m_stack->setCurrentWidget(popupView);
        request.openIn(popupView->page());
        updateNavigationUi();
    });

    connect(page, &QWebEnginePage::windowCloseRequested, this, [this, view, isPopup]() {
        if (isPopup) {
            closePopupView(view);
        }
    });

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    connect(page, &QWebEnginePage::permissionRequested, this, [](QWebEnginePermission permission) {
        permission.deny();
    });
#else
    connect(page, &QWebEnginePage::featurePermissionRequested,
            this, [page](const QUrl &origin, QWebEnginePage::Feature feature) {
                page->setFeaturePermission(origin, feature, QWebEnginePage::PermissionDeniedByUser);
            });
#endif

    connect(page, &QWebEnginePage::fileSystemAccessRequested,
            this, [](QWebEngineFileSystemAccessRequest request) {
                request.reject();
            });

    connect(page, &QWebEnginePage::registerProtocolHandlerRequested,
            this, [](QWebEngineRegisterProtocolHandlerRequest request) {
                request.reject();
            });

#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
    connect(page, &QWebEnginePage::desktopMediaRequested,
            this, [](const QWebEngineDesktopMediaRequest &request) {
                request.cancel();
            });

    // Cancel Passkey/WebAuthn prompts cleanly so providers like Apple ID don't hang
    // forever waiting for an unimplemented authenticator dialog and fall back to password + 2FA.
    connect(page, &QWebEnginePage::webAuthUxRequested,
            this, [](QWebEngineWebAuthUxRequest *request) {
                if (!request) {
                    return;
                }
                if (qEnvironmentVariableIsSet("OPENORBITAL_DEBUG_WEBLOGIN")) {
                    qWarning() << "[WebLogin] cancelling WebAuthn UX request for:"
                               << request->relyingPartyId() << "state:" << request->state();
                }
                request->cancel();
                QObject::connect(
                    request,
                    &QWebEngineWebAuthUxRequest::stateChanged,
                    request,
                    [request](QWebEngineWebAuthUxRequest::WebAuthUxState state) {
                        if (state != QWebEngineWebAuthUxRequest::WebAuthUxState::Cancelled
                            && state != QWebEngineWebAuthUxRequest::WebAuthUxState::Completed
                            && state != QWebEngineWebAuthUxRequest::WebAuthUxState::RequestFailed) {
                            request->cancel();
                        }
                    });
            });
#endif

    connect(page, &QWebEnginePage::renderProcessTerminated,
            this, [this, view, isPopup](QWebEnginePage::RenderProcessTerminationStatus, int) {
                if (m_disposed) {
                    return;
                }
                if (isPopup) {
                    closePopupView(view);
                    return;
                }
                if (!m_crashReloaded && m_mainView) {
                    m_crashReloaded = true;
                    m_statusLabel->setText(kTextCrash);
                    m_mainView->load(m_entryUrl);
                }
            });
}

QWebEngineView *WebLoginDialog::activeView() const
{
    return m_stack ? qobject_cast<QWebEngineView *>(m_stack->currentWidget()) : nullptr;
}

QWebEnginePage *WebLoginDialog::activePage() const
{
    QWebEngineView *view = activeView();
    return view ? view->page() : nullptr;
}

void WebLoginDialog::onCookieAdded(const QNetworkCookie &cookie)
{
    if (m_disposed || !OrbiClient::isOrbiCookieDomain(cookie.domain())) {
        return;
    }
    const QString path = cookie.path().isEmpty() ? QStringLiteral("/") : cookie.path();
    const CookieKey key{cookie.domain(), path, cookie.name()};
    m_cookies.insert(key, cookie);
}

void WebLoginDialog::onCookieRemoved(const QNetworkCookie &cookie)
{
    const QString path = cookie.path().isEmpty() ? QStringLiteral("/") : cookie.path();
    const CookieKey key{cookie.domain(), path, cookie.name()};
    m_cookies.remove(key);
}

void WebLoginDialog::onActiveUrlChanged(const QUrl &url)
{
    m_addressBar->setText(displayUrl(url));
    m_addressBar->setCursorPosition(0);
    updateNavigationUi();

    const QString host = url.host().toLower();
    if (host == QLatin1String("google.com") || host.endsWith(QLatin1String(".google.com"))) {
        m_statusLabel->setText(kTextGoogleWarning);
    } else if (host == QLatin1String("facebook.com") || host.endsWith(QLatin1String(".facebook.com"))) {
        m_statusLabel->setText(kTextFacebookWarning);
    } else if (m_statusLabel->text() == kTextGoogleWarning
               || m_statusLabel->text() == kTextFacebookWarning
               || m_statusLabel->text() == kTextExternalSchemeBlocked
               || m_statusLabel->text() == kTextNoSession) {
        m_statusLabel->setText(kTextGuide);
    }
}

void WebLoginDialog::onDoneClicked()
{
    if (m_disposed || !isOnOrbiSitePage()) {
        return;
    }
    if (m_cookies.isEmpty()) {
        m_statusLabel->setText(kTextNoSession);
        return;
    }
    accept();
}

void WebLoginDialog::onBackClicked()
{
    QWebEngineView *view = activeView();
    if (!view) {
        return;
    }
    if (view->history() && view->history()->canGoBack()) {
        view->back();
        return;
    }
    if (view != m_mainView) {
        closePopupView(view);
    }
}

void WebLoginDialog::closePopupView(QWebEngineView *popupView)
{
    if (!popupView || popupView == m_mainView || m_disposed) {
        return;
    }
    m_views.removeAll(popupView);
    if (m_stack) {
        m_stack->removeWidget(popupView);
        if (m_mainView) {
            m_stack->setCurrentWidget(m_mainView);
        }
    }
    if (QWebEnginePage *page = popupView->page()) {
        page->triggerAction(QWebEnginePage::Stop);
    }
    popupView->deleteLater();
    if (QWebEngineView *cur = activeView()) {
        onActiveUrlChanged(cur->url());
    }
}

bool WebLoginDialog::isOnOrbiSitePage() const
{
    QWebEnginePage *page = activePage();
    if (!page) {
        return false;
    }
    const QUrl url = page->url();
    const QString host = url.host().toLower();
    if (!OrbiClient::isOrbiCookieDomain(host)) {
        return false;
    }
    if (host == QLatin1String(config::kLoginHost)) {
        return false;
    }
    return true;
}

void WebLoginDialog::updateNavigationUi()
{
    if (m_disposed) {
        return;
    }
    m_doneBtn->setVisible(isOnOrbiSitePage());
    QWebEngineView *view = activeView();
    const bool canGoBack = view
        && ((view->history() && view->history()->canGoBack()) || view != m_mainView);
    m_backBtn->setEnabled(canGoBack);
}

QString WebLoginDialog::displayUrl(const QUrl &url)
{
    if (url.host().isEmpty()) {
        return url.scheme().isEmpty() ? QString() : url.scheme() + QLatin1Char(':');
    }
    const QString port = (url.port() != -1) ? (QLatin1Char(':') + QString::number(url.port())) : QString();
    const QString path = url.path().isEmpty() ? QStringLiteral("/") : url.path();
    return QStringLiteral("%1://%2%3%4").arg(url.scheme(), url.host(), port, path);
}

void WebLoginDialog::done(int result)
{
    QList<QNetworkCookie> captured;
    const bool accepted = (result == QDialog::Accepted);
    if (accepted) {
        captured = m_cookies.values();
    }
    disposeBrowser();
    QDialog::done(result);

    if (!m_emittedResult) {
        m_emittedResult = true;
        if (accepted && !captured.isEmpty()) {
            Q_EMIT cookiesCaptured(captured);
        } else {
            Q_EMIT loginCancelled();
        }
    }
}

void WebLoginDialog::disposeBrowser()
{
    if (m_disposed) {
        return;
    }
    m_disposed = true;
    m_cookies.clear();

    QWebEngineProfile *profile = m_profile;
    m_profile = nullptr;

    if (profile) {
        if (QWebEngineCookieStore *store = profile->cookieStore()) {
            disconnect(store, nullptr, this, nullptr);
            store->deleteAllCookies();
        }
        profile->clearHttpCache();
        profile->clearAllVisitedLinks();
    }

    const QList<QWebEngineView *> views = m_views;
    m_views.clear();
    m_mainView = nullptr;

    for (QWebEngineView *view : views) {
        if (!view) {
            continue;
        }
        if (QWebEnginePage *page = view->page()) {
            page->triggerAction(QWebEnginePage::Stop);
        }
        if (m_stack) {
            m_stack->removeWidget(view);
        }
        view->setParent(nullptr);
        view->deleteLater();
    }

    if (profile) {
        // Views (and their child pages) are queued for deletion ahead of profile.
        profile->setParent(nullptr);
        profile->deleteLater();
    }
}

} // namespace orbi
