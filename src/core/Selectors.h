#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QStringView>

#include <optional>

namespace orbi::selectors {

// Login form field names
inline constexpr const char *kLoginFieldId = "username";
inline constexpr const char *kLoginFieldPassword = "password";
inline constexpr const char *kLoginFieldReturnUrl = "url";

// Endpoints
QString timelineUrl(const QString &uid, qint64 offset, std::optional<int> limit = std::nullopt);
QString deletePostUrl(const QString &postId);

// Parsing & normalization helpers
std::optional<QString> postIdFromUrl(QStringView url);
QString unpadded(const QString &postId);
std::optional<QString> normalizeLockId(QStringView raw);
QStringList parseLockIds(const QString &rawInput);
QString canonicalPostUrl(const QString &href);
QString formatCreatedAt(const QString &raw);
std::optional<QString> extractOwnUserId(const QString &html);
std::optional<QString> extractProfileIdFromUrl(QStringView urlOrPath);
std::optional<QString> extractCanonicalProfileId(const QString &html);
std::optional<double> parseRetryAfterSeconds(
    const QByteArray &rawHeader,
    const QDateTime &nowUtc = QDateTime::currentDateTimeUtc());

// Post ids (unpadded, deduped) from a lock-list file: openORBItal JSON/CSV
// backups or plain text of numbers / orbi.kr URLs.
QStringList extractLockIdsFromFile(const QByteArray &bytes, const QString &filePath);

} // namespace orbi::selectors

