#include "AppController.h"
#include "core/Exporter.h"
#include "core/Selectors.h"
#include "platform/PlatformHelper.h"

#include <QClipboard>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMargins>
#include <QUrl>
#include <QWindow>

#include <algorithm>

namespace orbi {

AppController::AppController(QObject *parent)
    : QObject(parent)
    , m_backupDir(config::defaultBackupDir())
{
    // Auth signals
    connect(&m_client, &OrbiClient::loggedIn, this, [this](const QString &uid) {
        Q_UNUSED(uid);
        m_loggingIn = false;
        m_loggedIn = true;
        Q_EMIT loggingInChanged();
        Q_EMIT loggedInChanged();
        Q_EMIT actionAvailabilityChanged();
        setStatusText(QStringLiteral("로그인됨"));
        m_logModel.append(QStringLiteral("로그인 성공"));
    });

    connect(&m_client, &OrbiClient::loginFailed, this, [this](const QString &message) {
        m_loggingIn = false;
        m_loggedIn = false;
        Q_EMIT loggingInChanged();
        Q_EMIT loggedInChanged();
        Q_EMIT actionAvailabilityChanged();
        setStatusText(QStringLiteral("로그아웃 상태"));
        m_logModel.append(QStringLiteral("로그인 실패: %1").arg(message));
        Q_EMIT errorOccurred(QStringLiteral("로그인 실패"), message);
    });

    // Fetcher signals
    connect(&m_fetcher, &TimelineFetcher::progress, this, [this](int rows, int pages) {
        setStatusText(QStringLiteral("%1페이지 / %2건").arg(pages).arg(rows));
    });

    connect(&m_fetcher, &TimelineFetcher::finished, this, [this](const QVector<Post> &posts, bool stoppedEarly) {
        m_postModel.setRows(posts);
        setBusy(false);
        setStatusText(QStringLiteral("로그인됨"));

        if (stoppedEarly) {
            m_logModel.append(QStringLiteral("중단됨 — %1건까지 불러왔습니다").arg(posts.size()));
        } else if (posts.size() >= config::kMaxFetchPosts) {
            m_logModel.append(QStringLiteral("%1건 불러옴 (한도 %2개에서 멈춤)")
                                  .arg(posts.size())
                                  .arg(config::kMaxFetchPosts));
        } else {
            m_logModel.append(QStringLiteral("%1건 불러옴").arg(posts.size()));
        }
    });

    connect(&m_fetcher, &TimelineFetcher::failed, this, [this](const QString &message) {
        setBusy(false);
        setStatusText(m_loggedIn ? QStringLiteral("로그인됨") : QStringLiteral("로그아웃 상태"));
        m_logModel.append(QStringLiteral("목록 불러오기 실패: %1").arg(message));
        Q_EMIT errorOccurred(QStringLiteral("오류"), message);
    });

    // Deleter signals
    connect(&m_deleter, &BatchDeleter::rowDone, this, [this](const ActionResult &result) {
        m_postModel.markStatus(result.id, result.status);
        const QString statusStr = statusToString(result.status);
        const QString line = result.message.isEmpty()
            ? QStringLiteral("%1: %2").arg(result.id, statusStr)
            : QStringLiteral("%1: %2 %3").arg(result.id, statusStr, result.message);
        m_logModel.append(line);
    });

    connect(&m_deleter, &BatchDeleter::progress, this, [this](int done, int total) {
        setProgress(done, total, false);
    });

    connect(&m_deleter, &BatchDeleter::cooldownTick, this, [this](int remaining) {
        if (remaining > 0) {
            setCooldownText(
                QStringLiteral("429 (요청 과다) — %1초 후 같은 글을 다시 시도합니다").arg(remaining));
        } else {
            setCooldownText({});
        }
    });

    connect(&m_deleter, &BatchDeleter::finished, this, [this](const BatchSummary &summary) {
        platform::setBatchKeepAlive(false);
        setBusy(false);
        setCooldownText({});
        QString msg = QStringLiteral("완료 — 삭제 %1, 모의 %2, 건너뜀 %3, 실패 %4, 제한 %5")
                          .arg(summary.deleted)
                          .arg(summary.dryRun)
                          .arg(summary.skipped)
                          .arg(summary.failed)
                          .arg(summary.rateLimited);
        if (summary.aborted) {
            msg += QStringLiteral(" (중단됨)");
        }
        m_logModel.append(msg);
        Q_EMIT infoToast(msg);
    });

    connect(&m_deleter, &BatchDeleter::failed, this, [this](const QString &message) {
        platform::setBatchKeepAlive(false);
        setBusy(false);
        setCooldownText({});
        m_logModel.append(QStringLiteral("삭제 실패: %1").arg(message));
        Q_EMIT errorOccurred(QStringLiteral("오류"), message);
    });

    // Model signals
    connect(&m_postModel, &PostListModel::selectionChanged, this, [this](int) {
        Q_EMIT actionAvailabilityChanged();
    });
    connect(&m_postModel, &PostListModel::capReached, this, [this](int cap) {
        const QString msg = QStringLiteral("선택 한도 %1개에 도달했습니다.").arg(cap);
        m_logModel.append(msg);
        Q_EMIT infoToast(msg);
    });

    m_postModel.setLockBlockingSelection(modeIsDestructive(m_mode));
}

AppController::~AppController()
{
    platform::setBatchKeepAlive(false);
}

void AppController::setMode(int newMode)
{
    if (m_busy) {
        return;
    }
    const auto clamped = static_cast<AppMode>(std::clamp(newMode, 0, 2));
    if (m_mode == clamped) {
        return;
    }
    m_mode = clamped;
    m_postModel.setLockBlockingSelection(modeIsDestructive(m_mode));
    Q_EMIT modeChanged();
    Q_EMIT actionAvailabilityChanged();
}

bool AppController::canRunAction() const
{
    return m_loggedIn && !m_busy && m_postModel.selectedCount() > 0 && modeCanAct(m_mode);
}

void AppController::setDryRun(bool value)
{
    if (m_dryRun == value) {
        return;
    }
    m_dryRun = value;
    Q_EMIT dryRunChanged();
}

void AppController::setSafeMode(bool value)
{
    if (m_safeMode == value) {
        return;
    }
    m_safeMode = value;
    Q_EMIT safeModeChanged();
}

void AppController::setCooldownSeconds(int value)
{
    const int clamped = std::clamp(value, config::kMinCooldownSec, config::kUiMaxCooldownSec);
    if (m_cooldownSeconds == clamped) {
        return;
    }
    m_cooldownSeconds = clamped;
    Q_EMIT cooldownSecondsChanged();
}

void AppController::setBackupDir(const QString &urlOrPath)
{
    const QString normalized = platform::normalizeDirectoryPath(urlOrPath).trimmed();
    if (normalized.isEmpty() || normalized == m_backupDir) {
        return;
    }
    m_backupDir = normalized;
    Q_EMIT backupDirChanged();
}

bool AppController::isAndroid() const
{
    return platform::isAndroid();
}

bool AppController::webLoginAvailable() const
{
    return platform::isWebLoginSupported();
}

void AppController::login(const QString &userId, const QString &password)
{
    const QString trimmedId = userId.trimmed();
    if (trimmedId.isEmpty() || password.isEmpty()) {
        Q_EMIT errorOccurred(QStringLiteral("입력 필요"), QStringLiteral("아이디와 비밀번호를 입력하세요."));
        return;
    }
    if (m_loggingIn || m_loggedIn || m_webLoginOpen) {
        return;
    }

    m_loggingIn = true;
    Q_EMIT loggingInChanged();
    setStatusText(QStringLiteral("로그인 중..."));
    m_client.login(trimmedId, password);
}

void AppController::startWebLogin()
{
    if (m_loggingIn || m_loggedIn || m_webLoginOpen) {
        return;
    }
    if (!platform::isWebLoginSupported()) {
        Q_EMIT errorOccurred(
            QStringLiteral("웹 로그인 사용 불가"),
            QStringLiteral("이 데스크톱 빌드에 Qt6WebEngineWidgets가 포함되어 있지 않습니다.\n"
                           "cmake(Qt6WebEngineWidgets) 패키지를 설치한 뒤 다시 빌드하세요."));
        return;
    }

    const bool opened = platform::openWebLogin(
        QUrl(QString::fromLatin1(config::kLoginEntryUrl)),
        this,
        [this](const QList<QNetworkCookie> &cookies) {
            m_webLoginOpen = false;
            Q_EMIT webLoginOpenChanged();

            if (m_loggedIn || m_loggingIn) {
                return;
            }
            m_loggingIn = true;
            Q_EMIT loggingInChanged();
            setStatusText(QStringLiteral("웹 로그인 세션 확인 중..."));
            m_logModel.append(QStringLiteral("웹 로그인 세션 확인 중..."));
            m_client.loginWithCookies(cookies);
        },
        [this]() {
            m_webLoginOpen = false;
            Q_EMIT webLoginOpenChanged();
            if (!m_loggedIn && !m_loggingIn) {
                setStatusText(QStringLiteral("로그아웃 상태"));
            }
        });

    if (opened) {
        m_webLoginOpen = true;
        Q_EMIT webLoginOpenChanged();
        setStatusText(QStringLiteral("웹 로그인 진행 중..."));
    }
}

void AppController::fetchPosts()
{
    if (!m_loggedIn || m_busy) {
        return;
    }
    setBusy(true, true);
    setProgress(0, 0, true);
    m_logModel.append(QStringLiteral("%1: 목록 불러오는 중...").arg(modeLabel(m_mode)));
    // In Delete Mode, exclude locked posts from the 300-post fetch cap so users with
    // 300+ locked posts can still reach and delete unlocked posts further down.
    const QSet<QString> &excludeFromLimit =
        modeIsDestructive(m_mode) ? m_lockedIdSet : QSet<QString>{};
    m_fetcher.start(&m_client, config::kMaxFetchPosts, m_safeMode, std::nullopt, excludeFromLimit);
}

void AppController::exportSelected()
{
    if (!m_loggedIn || m_busy) {
        return;
    }
    const QVector<Post> selected = m_postModel.checkedPosts();
    if (selected.isEmpty()) {
        return;
    }

    setBusy(true, false);
    setProgress(0, 0, true);

    const ExportResult res = Exporter::exportPosts(selected, modeKey(m_mode), m_backupDir);
    setBusy(false);

    if (!res.ok) {
        m_logModel.append(QStringLiteral("백업 실패: %1").arg(res.error));
        Q_EMIT errorOccurred(QStringLiteral("오류"), res.error);
        return;
    }

    for (const QString &path : res.paths) {
        m_logModel.append(QStringLiteral("백업 저장: %1").arg(path));
    }
    Q_EMIT infoToast(QStringLiteral("백업 저장 완료 (%1건)").arg(selected.size()));
}

void AppController::startDelete()
{
    if (!m_loggedIn || m_busy || !modeIsDestructive(m_mode)) {
        return;
    }
    const QVector<Post> rawSelected = m_postModel.checkedPosts();
    QVector<Post> selected;
    selected.reserve(rawSelected.size());
    int skippedLocked = 0;
    for (const Post &post : rawSelected) {
        if (m_lockedIdSet.contains(selectors::unpadded(post.id))) {
            ++skippedLocked;
            continue;
        }
        selected.append(post);
    }
    if (skippedLocked > 0) {
        m_logModel.append(QStringLiteral("잠금된 글 %1건은 삭제에서 제외되었습니다.").arg(skippedLocked));
    }
    if (selected.isEmpty()) {
        if (skippedLocked > 0) {
            Q_EMIT infoToast(QStringLiteral("선택한 글이 모두 삭제 잠금 상태입니다."));
        }
        return;
    }

    setBusy(true, true);
    setProgress(0, static_cast<int>(selected.size()), false);

    const QString prefix = m_dryRun ? QStringLiteral("모의 실행") : QStringLiteral("삭제");
    m_logModel.append(QStringLiteral("%1 시작: %2건").arg(prefix).arg(selected.size()));

    if (!m_dryRun) {
        platform::setBatchKeepAlive(true);
    }
    m_deleter.start(
        &m_client,
        selected,
        m_dryRun,
        m_cooldownSeconds,
        m_safeMode,
        1000,
        std::nullopt,
        m_lockedIdSet);
}

void AppController::requestStop()
{
    if (!m_busy || !m_cancellable || m_stopRequested) {
        return;
    }
    m_stopRequested = true;
    Q_EMIT stopRequestedChanged();
    m_logModel.append(QStringLiteral("중단 요청됨 — 진행 중인 글까지 마치고 멈춥니다"));

    if (m_fetcher.running()) {
        m_fetcher.requestStop();
    }
    if (m_deleter.running()) {
        m_deleter.requestStop();
    }
}

void AppController::copyUrl(int row)
{
    const QString url = m_postModel.urlAt(row);
    if (url.isEmpty()) {
        return;
    }
    if (QClipboard *cb = QGuiApplication::clipboard()) {
        cb->setText(url);
    }
    m_logModel.append(QStringLiteral("링크 복사됨: %1").arg(url));
    Q_EMIT infoToast(QStringLiteral("링크가 클립보드에 복사되었습니다"));
}

void AppController::copyAllLogs()
{
    if (QClipboard *cb = QGuiApplication::clipboard()) {
        cb->setText(m_logModel.fullText());
    }
    Q_EMIT infoToast(QStringLiteral("로그가 클립보드에 복사되었습니다"));
}

void AppController::logMessage(const QString &message)
{
    m_logModel.append(message);
}

void AppController::addLockedIds(const QString &rawInput)
{
    const QStringList parsed = selectors::parseLockIds(rawInput);
    if (parsed.isEmpty()) {
        Q_EMIT infoToast(QStringLiteral("유효한 글 번호나 orbi.kr 링크를 입력하세요."));
        return;
    }

    int added = 0;
    for (const QString &id : parsed) {
        if (!m_lockedIdSet.contains(id)) {
            m_lockedIdSet.insert(id);
            m_lockedIds.append(id);
            ++added;
        }
    }

    if (added == 0) {
        Q_EMIT infoToast(QStringLiteral("이미 잠금 목록에 있는 글입니다."));
        return;
    }

    syncLockedIds();
    const QString msg = added == 1
        ? QStringLiteral("글 %1 삭제 잠금됨").arg(parsed.first())
        : QStringLiteral("글 %1건 삭제 잠금됨").arg(added);
    m_logModel.append(msg);
    Q_EMIT infoToast(msg);
}

void AppController::removeLockedId(const QString &id)
{
    const auto norm = selectors::normalizeLockId(id);
    const QString key = norm.value_or(id);
    if (!m_lockedIdSet.remove(key)) {
        return;
    }
    m_lockedIds.removeAll(key);
    syncLockedIds();
    m_logModel.append(QStringLiteral("글 %1 삭제 잠금 해제됨").arg(key));
}

void AppController::toggleLock(const QString &postId)
{
    const auto norm = selectors::normalizeLockId(postId);
    if (!norm.has_value()) {
        return;
    }
    if (m_lockedIdSet.contains(*norm)) {
        removeLockedId(*norm);
        Q_EMIT infoToast(QStringLiteral("잠금 해제: %1").arg(*norm));
    } else {
        m_lockedIdSet.insert(*norm);
        m_lockedIds.append(*norm);
        syncLockedIds();
        m_logModel.append(QStringLiteral("글 %1 삭제 잠금됨").arg(*norm));
        Q_EMIT infoToast(QStringLiteral("삭제 잠금: %1").arg(*norm));
    }
}

void AppController::clearLockedIds()
{
    if (m_lockedIds.isEmpty()) {
        return;
    }
    m_lockedIds.clear();
    m_lockedIdSet.clear();
    syncLockedIds();
    m_logModel.append(QStringLiteral("삭제 잠금 목록을 모두 비웠습니다."));
    Q_EMIT infoToast(QStringLiteral("삭제 잠금 목록을 모두 비웠습니다."));
}

void AppController::copyAllLockedIds()
{
    if (m_lockedIds.isEmpty()) {
        return;
    }
    if (QClipboard *cb = QGuiApplication::clipboard()) {
        cb->setText(m_lockedIds.join(QLatin1Char('\n')));
    }
    Q_EMIT infoToast(QStringLiteral("잠금 번호 %1건을 클립보드에 복사했습니다.").arg(m_lockedIds.size()));
}

QStringList AppController::extractLockIdsFromFileBytes(const QByteArray &bytes, const QString &filePath)
{
    QByteArray clean = bytes;
    if (clean.startsWith(QByteArray("\xEF\xBB\xBF", 3))) {
        clean.remove(0, 3);
    }

    QStringList out;
    auto addIfValid = [&](const QString &candidate) {
        if (const auto norm = selectors::normalizeLockId(candidate); norm.has_value()) {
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

    // 2. CSV backup (first column is `id` when header starts with `id,`)
    const QString text = QString::fromUtf8(clean);
    if (filePath.endsWith(QStringLiteral(".csv"), Qt::CaseInsensitive)) {
        const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &rawLine : lines) {
            const QString line = rawLine.trimmed();
            if (line.isEmpty() || line.startsWith(QStringLiteral("id,"), Qt::CaseInsensitive)) {
                continue;
            }
            const qsizetype comma = line.indexOf(QLatin1Char(','));
            const QString firstCol = (comma >= 0 ? line.left(comma) : line).trimmed();
            QString unquoted = firstCol;
            if (unquoted.size() >= 2 && unquoted.startsWith(QLatin1Char('"')) && unquoted.endsWith(QLatin1Char('"'))) {
                unquoted = unquoted.mid(1, unquoted.size() - 2);
            }
            addIfValid(unquoted);
        }
        if (!out.isEmpty()) {
            return out;
        }
    }

    // 3. Plain text (numbers or orbi.kr URLs separated by newlines/spaces/commas)
    return selectors::parseLockIds(text);
}

void AppController::importLockedIdsFromFile(const QString &fileUrlOrPath)
{
    const QString path = platform::normalizeDirectoryPath(fileUrlOrPath);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        Q_EMIT errorOccurred(QStringLiteral("불러오기 실패"),
                             QStringLiteral("파일을 열 수 없습니다: %1").arg(file.errorString()));
        return;
    }

    const QStringList parsed = extractLockIdsFromFileBytes(file.readAll(), path);
    if (parsed.isEmpty()) {
        Q_EMIT infoToast(QStringLiteral("파일에서 유효한 글 번호를 찾지 못했습니다."));
        return;
    }

    int added = 0;
    for (const QString &id : parsed) {
        if (!m_lockedIdSet.contains(id)) {
            m_lockedIdSet.insert(id);
            m_lockedIds.append(id);
            ++added;
        }
    }

    if (added == 0) {
        Q_EMIT infoToast(QStringLiteral("파일의 글 %1건이 모두 이미 잠금되어 있습니다.").arg(parsed.size()));
        return;
    }

    syncLockedIds();
    const QString msg = QStringLiteral("파일에서 %1건 삭제 잠금 추가됨 (총 %2건)")
                            .arg(added)
                            .arg(m_lockedIds.size());
    m_logModel.append(msg);
    Q_EMIT infoToast(msg);
}

void AppController::exportLockedIdsToFile(const QString &fileUrlOrPath)
{
    if (m_lockedIds.isEmpty()) {
        Q_EMIT infoToast(QStringLiteral("내보낼 잠금 번호가 없습니다."));
        return;
    }

    const QString path = platform::normalizeDirectoryPath(fileUrlOrPath);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        Q_EMIT errorOccurred(QStringLiteral("내보내기 실패"),
                             QStringLiteral("파일을 저장할 수 없습니다: %1").arg(file.errorString()));
        return;
    }

    const QByteArray bytes = (m_lockedIds.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8();
    if (file.write(bytes) != bytes.size()) {
        Q_EMIT errorOccurred(QStringLiteral("내보내기 실패"),
                             QStringLiteral("파일 쓰기 오류: %1").arg(file.errorString()));
        return;
    }

    const QString msg = QStringLiteral("잠금 목록 %1건 저장: %2").arg(m_lockedIds.size()).arg(path);
    m_logModel.append(msg);
    Q_EMIT infoToast(QStringLiteral("잠금 목록 %1건 내보내기 완료").arg(m_lockedIds.size()));
}

void AppController::syncLockedIds()
{
    m_lockModel.setIds(m_lockedIds);
    m_postModel.setLockedIds(m_lockedIdSet);
    Q_EMIT lockedIdsChanged();
    Q_EMIT actionAvailabilityChanged();
}

void AppController::setBusy(bool busy, bool cancellable)
{
    m_busy = busy;
    m_cancellable = cancellable;
    if (busy) {
        m_stopRequested = false;
        Q_EMIT stopRequestedChanged();
    } else {
        setProgress(0, 0, false);
    }
    Q_EMIT busyChanged();
    Q_EMIT actionAvailabilityChanged();
}

void AppController::setStatusText(const QString &text)
{
    if (m_statusText == text) {
        return;
    }
    m_statusText = text;
    Q_EMIT statusTextChanged();
}

void AppController::setCooldownText(const QString &text)
{
    if (m_cooldownText == text) {
        return;
    }
    m_cooldownText = text;
    Q_EMIT cooldownTextChanged();
}

void AppController::setProgress(int value, int max, bool indeterminate)
{
    m_progressValue = value;
    m_progressMax = max;
    m_progressIndeterminate = indeterminate;
    Q_EMIT progressChanged();
}

void AppController::attachWindow(QWindow *window)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    if (!window) {
        return;
    }
    auto updateMargins = [this, window]() {
        const QMargins m = window->safeAreaMargins();
        if (m_safeTop != m.top()
            || m_safeBottom != m.bottom()
            || m_safeLeft != m.left()
            || m_safeRight != m.right()) {
            m_safeTop = m.top();
            m_safeBottom = m.bottom();
            m_safeLeft = m.left();
            m_safeRight = m.right();
            Q_EMIT safeAreaChanged();
        }
    };
    updateMargins();
    connect(window, &QWindow::safeAreaMarginsChanged, this, [updateMargins](QMargins) {
        updateMargins();
    });
#else
    Q_UNUSED(window);
#endif
}

} // namespace orbi

