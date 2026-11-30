#include "PlatformHelper.h"
#include "core/OrbiClient.h"

#include <QMetaObject>
#include <QPointer>
#include <QUrl>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QMutex>
#include <QMutexLocker>
#include <jni.h>
#elif defined(OPENORBITAL_HAS_WEBENGINE)
#include "WebLoginDialog.h"
#endif

namespace orbi::platform {

namespace {

#ifdef Q_OS_ANDROID
struct PendingAndroidWebLogin {
    QPointer<QObject> receiver;
    std::function<void(const QList<QNetworkCookie> &)> onCookies;
    std::function<void()> onCancelled;
    bool active = false;
};

QMutex &androidLoginMutex()
{
    static QMutex m;
    return m;
}

PendingAndroidWebLogin &pendingAndroidLogin()
{
    static PendingAndroidWebLogin state;
    return state;
}

void nativeOnWebLoginCookies(JNIEnv * /*env*/, jclass /*clazz*/, jstring jCookieHeader)
{
    const QString cookieHeader = jCookieHeader ? QJniObject(jCookieHeader).toString() : QString();
    const QList<QNetworkCookie> cookies = OrbiClient::parseCookieHeader(cookieHeader);

    PendingAndroidWebLogin taken;
    {
        QMutexLocker lock(&androidLoginMutex());
        if (!pendingAndroidLogin().active) {
            return;
        }
        taken = std::move(pendingAndroidLogin());
        pendingAndroidLogin() = PendingAndroidWebLogin{};
    }

    if (taken.receiver && taken.onCookies) {
        QMetaObject::invokeMethod(
            taken.receiver,
            [cb = std::move(taken.onCookies), cookies]() { cb(cookies); },
            Qt::QueuedConnection);
    }
}

void nativeOnWebLoginCancelled(JNIEnv * /*env*/, jclass /*clazz*/)
{
    PendingAndroidWebLogin taken;
    {
        QMutexLocker lock(&androidLoginMutex());
        if (!pendingAndroidLogin().active) {
            return;
        }
        taken = std::move(pendingAndroidLogin());
        pendingAndroidLogin() = PendingAndroidWebLogin{};
    }

    if (taken.receiver && taken.onCancelled) {
        QMetaObject::invokeMethod(
            taken.receiver,
            [cb = std::move(taken.onCancelled)]() { cb(); },
            Qt::QueuedConnection);
    }
}

bool ensureAndroidWebLoginNativesRegistered()
{
    static bool registered = []() {
        static const JNINativeMethod kMethods[] = {
            {"nativeOnWebLoginCookies", "(Ljava/lang/String;)V", reinterpret_cast<void *>(nativeOnWebLoginCookies)},
            {"nativeOnWebLoginCancelled", "()V", reinterpret_cast<void *>(nativeOnWebLoginCancelled)},
        };
        QJniEnvironment env;
        return env.registerNativeMethods(
            "io/github/openorbital/PlatformBridge",
            kMethods,
            static_cast<int>(sizeof(kMethods) / sizeof(kMethods[0])));
    }();
    return registered;
}
#elif defined(OPENORBITAL_HAS_WEBENGINE)
QPointer<WebLoginDialog> &activeDesktopLoginDialog()
{
    static QPointer<WebLoginDialog> dlg;
    return dlg;
}
#endif

} // namespace

void setBatchKeepAlive(bool active)
{
#ifdef Q_OS_ANDROID
    const QJniObject activity = QNativeInterface::QAndroidApplication::context();
    QJniObject::callStaticMethod<void>(
        "io/github/openorbital/PlatformBridge",
        "setKeepAlive",
        "(Landroid/app/Activity;Z)V",
        activity.object<jobject>(),
        static_cast<jboolean>(active));
#else
    Q_UNUSED(active);
#endif
}

QString normalizeDirectoryPath(const QString &urlOrPath)
{
    const QUrl url(urlOrPath);
    if (url.isValid() && url.isLocalFile()) {
        return url.toLocalFile();
    }
    return urlOrPath;
}

bool isAndroid()
{
#ifdef Q_OS_ANDROID
    return true;
#else
    return false;
#endif
}

bool isWebLoginSupported()
{
#if defined(Q_OS_ANDROID) || defined(OPENORBITAL_HAS_WEBENGINE)
    return true;
#else
    return false;
#endif
}

bool openWebLogin(
    const QUrl &entryUrl,
    QObject *receiver,
    std::function<void(const QList<QNetworkCookie> &)> onCookies,
    std::function<void()> onCancelled)
{
#ifdef Q_OS_ANDROID
    if (!ensureAndroidWebLoginNativesRegistered()) {
        return false;
    }
    {
        QMutexLocker lock(&androidLoginMutex());
        if (pendingAndroidLogin().active) {
            return false;
        }
        pendingAndroidLogin().receiver = receiver;
        pendingAndroidLogin().onCookies = std::move(onCookies);
        pendingAndroidLogin().onCancelled = std::move(onCancelled);
        pendingAndroidLogin().active = true;
    }

    const QJniObject activity = QNativeInterface::QAndroidApplication::context();
    const QJniObject jUrl = QJniObject::fromString(entryUrl.toString());
    QJniObject::callStaticMethod<void>(
        "io/github/openorbital/PlatformBridge",
        "openWebLogin",
        "(Landroid/app/Activity;Ljava/lang/String;)V",
        activity.object<jobject>(),
        jUrl.object<jstring>());
    return true;
#elif defined(OPENORBITAL_HAS_WEBENGINE)
    if (activeDesktopLoginDialog()) {
        activeDesktopLoginDialog()->raise();
        activeDesktopLoginDialog()->activateWindow();
        return false;
    }

    auto *dialog = new WebLoginDialog(entryUrl);
    activeDesktopLoginDialog() = dialog;

    QPointer<QObject> guard(receiver);
    QObject::connect(
        dialog,
        &WebLoginDialog::cookiesCaptured,
        dialog,
        [guard, cb = std::move(onCookies)](const QList<QNetworkCookie> &cookies) {
            if (guard && cb) {
                QMetaObject::invokeMethod(
                    guard,
                    [cb, cookies]() { cb(cookies); },
                    Qt::QueuedConnection);
            }
        });
    QObject::connect(
        dialog,
        &WebLoginDialog::loginCancelled,
        dialog,
        [guard, cb = std::move(onCancelled)]() {
            if (guard && cb) {
                QMetaObject::invokeMethod(
                    guard,
                    [cb]() { cb(); },
                    Qt::QueuedConnection);
            }
        });

    dialog->open();
    return true;
#else
    Q_UNUSED(entryUrl);
    Q_UNUSED(receiver);
    Q_UNUSED(onCookies);
    Q_UNUSED(onCancelled);
    return false;
#endif
}

} // namespace orbi::platform
