#include "Selectors.h"
#include "Config.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>
#include <QTimeZone>
#include <QUrl>

#include <algorithm>

namespace orbi::selectors {

QString timelineUrl(const QString &uid, qint64 offset, std::optional<int> limit)
{
    QString url = QStringLiteral("%1/api/v1/user/%2/timeline?offset=%3")
                      .arg(QString::fromLatin1(config::kSite), uid)
                      .arg(offset);
    if (limit.has_value()) {
        url += QStringLiteral("&limit=%1").arg(*limit);
    }
    return url;
}

QString deletePostUrl(const QString &postId)
{
    return QStringLiteral("%1/delete/%2")
        .arg(QString::fromLatin1(config::kSite), unpadded(postId));
}

std::optional<QString> postIdFromUrl(QStringView url)
{
    static const QRegularExpression kPostIdRe(QStringLiteral(R"(/(\d{8,})(?:/|$|\?))"));
    const QRegularExpressionMatch match = kPostIdRe.matchView(url);
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    return match.captured(1);
}

QString unpadded(const QString &postId)
{
    bool ok = false;
    const qint64 numeric = postId.toLongLong(&ok);
    if (ok) {
        return QString::number(numeric);
    }
    QString trimmed = postId;
    while (trimmed.size() > 1 && trimmed.startsWith(QLatin1Char('0'))) {
        trimmed.remove(0, 1);
    }
    return trimmed;
}

std::optional<QString> normalizeLockId(QStringView raw)
{
    const QString trimmed = raw.trimmed().toString();
    if (trimmed.isEmpty()) {
        return std::nullopt;
    }

    // Full or relative URL, e.g. "https://orbi.kr/00080577654/title"
    if (const auto fromUrl = postIdFromUrl(trimmed); fromUrl.has_value()) {
        const QString norm = unpadded(*fromUrl);
        return norm == QLatin1String("0") ? std::nullopt : std::optional<QString>(norm);
    }

    // Plain numeric ID, padded ("00080577654") or unpadded ("80577654")
    static const QRegularExpression kDigitsRe(QStringLiteral(R"(^\d+$)"));
    if (!kDigitsRe.match(trimmed).hasMatch()) {
        return std::nullopt;
    }
    const QString norm = unpadded(trimmed);
    if (norm == QLatin1String("0")) {
        return std::nullopt;
    }
    return norm;
}

QStringList parseLockIds(const QString &rawInput)
{
    static const QRegularExpression kSplitRe(QStringLiteral(R"([\s,;]+)"));
    const QStringList tokens = rawInput.split(kSplitRe, Qt::SkipEmptyParts);
    QStringList out;
    for (const QString &token : tokens) {
        if (const auto norm = normalizeLockId(token); norm.has_value()) {
            if (!out.contains(*norm)) {
                out.append(*norm);
            }
        }
    }
    return out;
}

QString canonicalPostUrl(const QString &href)
{
    const QUrl base(QString::fromLatin1(config::kSite));
    QUrl resolved = base.resolved(QUrl(href));
    resolved.setQuery(QString());
    resolved.setFragment(QString());
    return resolved.toString();
}

QString formatCreatedAt(const QString &raw)
{
    QString out = raw;
    const qsizetype tPos = out.indexOf(QLatin1Char('T'));
    if (tPos >= 0) {
        out.replace(tPos, 1, QLatin1Char(' '));
    }
    return out;
}

std::optional<QString> extractOwnUserId(const QString &html)
{
    // Primary: GTM data layer `user_id: "12345"`
    static const QRegularExpression kOwnUserIdRe(
        QStringLiteral(R"(user_id:\s*["'](\d+)["'])"));
    const QRegularExpressionMatch primary = kOwnUserIdRe.match(html);
    if (primary.hasMatch()) {
        return primary.captured(1);
    }

    // Fallback: `div.member-box` containing `<a ... class="...nickname..." ... imin="12345">`
    // Handles arbitrary attribute ordering without requiring a C HTML parser.
    static const QRegularExpression kMemberBoxRe(
        QStringLiteral(R"(<div\b[^>]*class\s*=\s*["'][^"']*\bmember-box\b[^"']*["'][^>]*>([\s\S]{0,4096}))"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch boxMatch = kMemberBoxRe.match(html);
    if (!boxMatch.hasMatch()) {
        return std::nullopt;
    }

    const QString snippet = boxMatch.captured(1);
    static const QRegularExpression kAnchorRe(
        QStringLiteral(R"(<a\b([^>]*)>)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kNicknameClassRe(
        QStringLiteral(R"(\bclass\s*=\s*["'][^"']*\bnickname\b[^"']*["'])"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kIminAttrRe(
        QStringLiteral(R"(\bimin\s*=\s*["'](\d+)["'])"),
        QRegularExpression::CaseInsensitiveOption);

    QRegularExpressionMatchIterator it = kAnchorRe.globalMatch(snippet);
    while (it.hasNext()) {
        const QString attrs = it.next().captured(1);
        if (!kNicknameClassRe.match(attrs).hasMatch()) {
            continue;
        }
        const QRegularExpressionMatch imin = kIminAttrRe.match(attrs);
        if (imin.hasMatch()) {
            return imin.captured(1);
        }
    }
    return std::nullopt;
}

std::optional<QString> extractProfileIdFromUrl(QStringView urlOrPath)
{
    const QUrl parsed(urlOrPath.toString());
    const QString path = parsed.isValid() ? parsed.path() : urlOrPath.toString();
    const QStringList segments = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    for (qsizetype i = 0; i + 1 < segments.size(); ++i) {
        if (segments[i].compare(QLatin1String("profile"), Qt::CaseInsensitive) != 0) {
            continue;
        }
        const QString &candidate = segments[i + 1];
        if (!candidate.isEmpty() && candidate.size() <= 20
            && std::all_of(candidate.cbegin(), candidate.cend(), [](QChar ch) { return ch.isDigit(); })) {
            return candidate;
        }
    }
    return std::nullopt;
}

std::optional<QString> extractCanonicalProfileId(const QString &html)
{
    // Inspect <link ...> and <meta ...> attributes regardless of attribute order.
    static const QRegularExpression kTagRe(
        QStringLiteral(R"(<(?:link|meta)\b([^>]+)>)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kCanonicalAttrRe(
        QStringLiteral(R"(\brel\s*=\s*["']canonical["'])"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kOgUrlAttrRe(
        QStringLiteral(R"(\bproperty\s*=\s*["']og:url["'])"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kHrefAttrRe(
        QStringLiteral(R"(\bhref\s*=\s*["']([^"']+)["'])"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kContentAttrRe(
        QStringLiteral(R"(\bcontent\s*=\s*["']([^"']+)["'])"),
        QRegularExpression::CaseInsensitiveOption);

    QRegularExpressionMatchIterator it = kTagRe.globalMatch(html);
    while (it.hasNext()) {
        const QString attrs = it.next().captured(1);
        if (kCanonicalAttrRe.match(attrs).hasMatch()) {
            if (const auto href = kHrefAttrRe.match(attrs); href.hasMatch()) {
                if (const auto id = extractProfileIdFromUrl(href.captured(1)); id.has_value()) {
                    return id;
                }
            }
        } else if (kOgUrlAttrRe.match(attrs).hasMatch()) {
            if (const auto content = kContentAttrRe.match(attrs); content.hasMatch()) {
                if (const auto id = extractProfileIdFromUrl(content.captured(1)); id.has_value()) {
                    return id;
                }
            }
        }
    }
    return std::nullopt;
}

std::optional<double> parseRetryAfterSeconds(const QByteArray &rawHeader, const QDateTime &nowUtc)
{
    const QString trimmed = QString::fromLatin1(rawHeader).trimmed();
    if (trimmed.isEmpty()) {
        return std::nullopt;
    }

    bool ok = false;
    double seconds = trimmed.toDouble(&ok);
    if (!ok) {
        // RFC 9110 HTTP-date (e.g. "Wed, 21 Oct 2015 07:28:00 GMT")
        QDateTime parsed = QDateTime::fromString(trimmed, Qt::RFC2822Date);
        if (!parsed.isValid()) {
            static const QStringList kFormats = {
                QStringLiteral("ddd, dd MMM yyyy HH:mm:ss 'GMT'"),
                QStringLiteral("ddd, dd MMM yyyy HH:mm:ss 'UTC'"),
                QStringLiteral("dddd, dd-MMM-yy HH:mm:ss 'GMT'"),
                QStringLiteral("ddd MMM d HH:mm:ss yyyy"),
            };
            const QLocale cLocale = QLocale::c();
            for (const QString &fmt : kFormats) {
                parsed = cLocale.toDateTime(trimmed, fmt);
                if (parsed.isValid()) {
                    parsed.setTimeZone(QTimeZone::utc());
                    break;
                }
            }
        }
        if (!parsed.isValid()) {
            return std::nullopt;
        }
        const QDateTime targetUtc = parsed.toUTC();
        const QDateTime refUtc = nowUtc.toUTC();
        seconds = static_cast<double>(refUtc.msecsTo(targetUtc)) / 1000.0;
    }

    return std::clamp(
        seconds,
        static_cast<double>(config::kMinCooldownSec),
        static_cast<double>(config::kMaxCooldownSec));
}

QStringList extractLockIdsFromFile(const QByteArray &bytes, const QString &filePath)
{
    QByteArray clean = bytes;
    if (clean.startsWith(QByteArray("\xEF\xBB\xBF", 3))) {
        clean.remove(0, 3);
    }

    QStringList out;
    auto addIfValid = [&](const QString &candidate) {
        if (const auto norm = normalizeLockId(candidate); norm.has_value()) {
            if (!out.contains(*norm)) {
                out.append(*norm);
            }
        }
    };

    // 1. JSON backup exported by openORBItal (array of {id, url, ...})
    if (filePath.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive)
        || clean.trimmed().startsWith('[')) {
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(clean, &err);
        if (err.error == QJsonParseError::NoError && doc.isArray()) {
            for (const QJsonValue &val : doc.array()) {
                if (val.isObject()) {
                    const QJsonObject obj = val.toObject();
                    addIfValid(obj.value(QStringLiteral("id")).toString());
                    addIfValid(obj.value(QStringLiteral("url")).toString());
                } else if (val.isString()) {
                    addIfValid(val.toString());
                }
            }
            return out;
        }
    }

    // 2. CSV backup: take the first field of each RFC 4180 record. Quoted fields
    // (our titles) may contain commas and newlines, so a plain line split would
    // read title fragments as extra post ids.
    const QString text = QString::fromUtf8(clean);
    if (filePath.endsWith(QStringLiteral(".csv"), Qt::CaseInsensitive)) {
        QString firstField;
        bool inQuotes = false;
        bool inFirstField = true;
        auto endRecord = [&]() {
            const QString field = firstField.trimmed();
            if (field.compare(QLatin1String("id"), Qt::CaseInsensitive) != 0) {
                addIfValid(field);
            }
            firstField.clear();
            inFirstField = true;
        };
        for (qsizetype i = 0; i < text.size(); ++i) {
            const QChar ch = text.at(i);
            if (inQuotes) {
                if (ch == QLatin1Char('"')) {
                    if (i + 1 < text.size() && text.at(i + 1) == QLatin1Char('"')) {
                        if (inFirstField) {
                            firstField += ch;
                        }
                        ++i;
                    } else {
                        inQuotes = false;
                    }
                } else if (inFirstField) {
                    firstField += ch;
                }
            } else if (ch == QLatin1Char('"')) {
                inQuotes = true;
            } else if (ch == QLatin1Char(',')) {
                inFirstField = false;
            } else if (ch == QLatin1Char('\n')) {
                endRecord();
            } else if (ch != QLatin1Char('\r') && inFirstField) {
                firstField += ch;
            }
        }
        endRecord();
        if (!out.isEmpty()) {
            return out;
        }
    }

    // 3. Plain text (numbers or orbi.kr URLs separated by newlines/spaces/commas)
    return parseLockIds(text);
}

} // namespace orbi::selectors
