#pragma once

#include <QDir>
#include <QStandardPaths>
#include <QString>

namespace orbi::config {

// Hosts / URLs
inline constexpr const char *kSite = "https://orbi.kr";
inline constexpr const char *kCookieDomain = "orbi.kr";
inline constexpr const char *kLoginHost = "login.orbi.kr";
inline constexpr const char *kLoginPath = "/login";
inline constexpr const char *kLoginPostUrl = "https://login.orbi.kr/login";
inline constexpr const char *kLoginEntryUrl =
    "https://login.orbi.kr/login?url=https%3A%2F%2Forbi.kr%2F";
inline constexpr const char *kProfileUrl = "https://orbi.kr/profile";
inline constexpr const char *kUserAgent =
    "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/151.0.0.0 Safari/537.36";

// Rate-limit / cooldown rules
inline constexpr int kDeleteCooldownSec = 60;
inline constexpr int kMinCooldownSec = 5;
inline constexpr int kMaxCooldownSec = 300;
inline constexpr int kUiMaxCooldownSec = 600;
inline constexpr int kRateLimitRetries = 2;

// Safety limits
inline constexpr int kMaxBatch = 300;
inline constexpr int kMaxConsecutiveFailures = 3;

// Pacing (milliseconds)
inline constexpr qint64 kPaceStartMs = 500;
inline constexpr qint64 kPaceFloorMs = 500;
inline constexpr qint64 kPaceCeilingMs = 8000;
inline constexpr int kPaceSpeedupAfter = 5;
inline constexpr double kPaceBackoffFactor = 4.0;
inline constexpr qint64 kSafeModeDelayMs = 2000;

// Timeline read pacing
inline constexpr qint64 kListPaceStartMs = 150;
inline constexpr qint64 kListPaceFloorMs = 150;
inline constexpr int kListRateLimitRetries = 5;
inline constexpr qint64 kListSafeModeDelayMs = 500;

// HTTP / Pagination
inline constexpr int kHttpTimeoutMs = 20000;
inline constexpr int kMaxPages = 200;
inline constexpr int kMaxFetchPosts = 300;
inline constexpr int kTimelinePageSize = 30;

inline QString defaultBackupDir()
{
#ifdef Q_OS_ANDROID
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(base).filePath(QStringLiteral("orbi-backups"));
#else
    return QDir(QDir::homePath()).filePath(QStringLiteral("orbi-backups"));
#endif
}

} // namespace orbi::config

