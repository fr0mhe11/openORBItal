#pragma once

#include <QMetaType>
#include <QObject>
#include <QString>

#include <optional>

namespace orbi {

Q_NAMESPACE

enum class ActionStatus {
    None = 0,
    Deleted,
    SkippedDryRun,
    Skipped,
    Failed,
    RateLimited,
};
Q_ENUM_NS(ActionStatus)

enum class AppMode {
    Timeline = 0,
    DeletePosts,
    ExportPosts,
};
Q_ENUM_NS(AppMode)

inline QString statusToString(ActionStatus status)
{
    switch (status) {
    case ActionStatus::Deleted:
        return QStringLiteral("DELETED");
    case ActionStatus::SkippedDryRun:
        return QStringLiteral("SKIPPED_DRY_RUN");
    case ActionStatus::Skipped:
        return QStringLiteral("SKIPPED");
    case ActionStatus::Failed:
        return QStringLiteral("FAILED");
    case ActionStatus::RateLimited:
        return QStringLiteral("RATE_LIMITED");
    case ActionStatus::None:
        return {};
    }
    return {};
}

inline QString modeKey(AppMode mode)
{
    switch (mode) {
    case AppMode::Timeline:
        return QStringLiteral("timeline");
    case AppMode::DeletePosts:
        return QStringLiteral("delete_posts");
    case AppMode::ExportPosts:
        return QStringLiteral("export_posts");
    }
    return QStringLiteral("timeline");
}

inline QString modeLabel(AppMode mode)
{
    switch (mode) {
    case AppMode::Timeline:
        return QStringLiteral("타임라인 조회 (읽기 전용)");
    case AppMode::DeletePosts:
        return QStringLiteral("내 글 삭제하기");
    case AppMode::ExportPosts:
        return QStringLiteral("백업 export (내 글)");
    }
    return {};
}

inline QString modeActionLabel(AppMode mode)
{
    switch (mode) {
    case AppMode::ExportPosts:
        return QStringLiteral("선택 백업");
    case AppMode::Timeline:
    case AppMode::DeletePosts:
        return QStringLiteral("선택 삭제");
    }
    return {};
}

inline bool modeIsDestructive(AppMode mode)
{
    return mode == AppMode::DeletePosts;
}

inline bool modeCanAct(AppMode mode)
{
    return mode == AppMode::DeletePosts || mode == AppMode::ExportPosts;
}

struct Post {
    QString id;        // Zero-padded string, e.g. "00079186801"
    QString title;
    QString url;
    QString createdAt;

    bool operator==(const Post &other) const = default;
};

struct ActionResult {
    QString id;
    ActionStatus status = ActionStatus::Failed;
    QString message;
    std::optional<double> retryAfterSec;
    // Server redirected the delete (to the login page): the session is gone and
    // every remaining row would fail the same way.
    bool sessionExpired = false;

    [[nodiscard]] bool ok() const
    {
        return status == ActionStatus::Deleted
            || status == ActionStatus::SkippedDryRun
            || status == ActionStatus::Skipped;
    }
};

struct BatchSummary {
    int deleted = 0;
    int dryRun = 0;
    int skipped = 0;
    int failed = 0;
    int rateLimited = 0;
    bool aborted = false;
    bool sessionExpired = false;

    void add(const ActionResult &result)
    {
        switch (result.status) {
        case ActionStatus::Deleted:
            ++deleted;
            break;
        case ActionStatus::SkippedDryRun:
            ++dryRun;
            break;
        case ActionStatus::Skipped:
            ++skipped;
            break;
        case ActionStatus::RateLimited:
            ++rateLimited;
            break;
        case ActionStatus::Failed:
        case ActionStatus::None:
            ++failed;
            break;
        }
    }
};

} // namespace orbi

Q_DECLARE_METATYPE(orbi::Post)
Q_DECLARE_METATYPE(orbi::ActionResult)
Q_DECLARE_METATYPE(orbi::BatchSummary)

