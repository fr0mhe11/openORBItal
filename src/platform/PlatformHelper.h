#pragma once

#include <QList>
#include <QNetworkCookie>
#include <QObject>
#include <QString>
#include <QUrl>

#include <functional>

namespace orbi::platform {

// Keep CPU/network awake while a long deletion batch is running on Android.
// No-op on Linux/desktop platforms.
void setBatchKeepAlive(bool active);

// Normalize a directory URL or local path returned from QtQuick FolderDialog.
QString normalizeDirectoryPath(const QString &urlOrPath);

// True when running on Android.
bool isAndroid();

// True when embedded browser login is available on this platform/build
// (Qt6WebEngineWidgets on desktop, native Android WebView on Android).
bool isWebLoginSupported();

// Opens the platform's embedded browser dialog at entryUrl (official orbi.kr login).
// Delivers captured orbi.kr cookies or cancellation asynchronously on receiver's thread.
// Returns false if embedded web login is unavailable or already open.
bool openWebLogin(
    const QUrl &entryUrl,
    QObject *receiver,
    std::function<void(const QList<QNetworkCookie> &)> onCookies,
    std::function<void()> onCancelled);

} // namespace orbi::platform
