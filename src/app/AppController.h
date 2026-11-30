#pragma once

#include "LockListModel.h"
#include "LogModel.h"
#include "PostListModel.h"
#include "core/BatchDeleter.h"
#include "core/Config.h"
#include "core/Models.h"
#include "core/OrbiClient.h"
#include "core/TimelineFetcher.h"

#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

class QWindow;

namespace orbi {

// Central QML-facing controller coordinating auth, fetching, exporting, and batch deletion.
class AppController : public QObject {
    Q_OBJECT

    Q_PROPERTY(PostListModel *postModel READ postModel CONSTANT)
    Q_PROPERTY(LockListModel *lockModel READ lockModel CONSTANT)
    Q_PROPERTY(LogModel *logModel READ logModel CONSTANT)

    Q_PROPERTY(bool loggedIn READ loggedIn NOTIFY loggedInChanged)
    Q_PROPERTY(bool loggingIn READ loggingIn NOTIFY loggingInChanged)
    Q_PROPERTY(bool webLoginOpen READ webLoginOpen NOTIFY webLoginOpenChanged)
    Q_PROPERTY(bool webLoginAvailable READ webLoginAvailable CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool cancellable READ cancellable NOTIFY busyChanged)
    Q_PROPERTY(bool stopRequested READ stopRequested NOTIFY stopRequestedChanged)

    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(QString modeLabel READ currentModeLabel NOTIFY modeChanged)
    Q_PROPERTY(QString actionLabel READ currentActionLabel NOTIFY modeChanged)
    Q_PROPERTY(bool destructiveMode READ destructiveMode NOTIFY modeChanged)
    Q_PROPERTY(bool canRunAction READ canRunAction NOTIFY actionAvailabilityChanged)

    Q_PROPERTY(bool dryRun READ dryRun WRITE setDryRun NOTIFY dryRunChanged)
    Q_PROPERTY(bool safeMode READ safeMode WRITE setSafeMode NOTIFY safeModeChanged)
    Q_PROPERTY(int cooldownSeconds READ cooldownSeconds WRITE setCooldownSeconds NOTIFY cooldownSecondsChanged)
    Q_PROPERTY(QString backupDir READ backupDir WRITE setBackupDir NOTIFY backupDirChanged)
    Q_PROPERTY(QStringList lockedIds READ lockedIds NOTIFY lockedIdsChanged)
    Q_PROPERTY(int lockedCount READ lockedCount NOTIFY lockedIdsChanged)

    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    Q_PROPERTY(QString cooldownText READ cooldownText NOTIFY cooldownTextChanged)
    Q_PROPERTY(int progressValue READ progressValue NOTIFY progressChanged)
    Q_PROPERTY(int progressMax READ progressMax NOTIFY progressChanged)
    Q_PROPERTY(bool progressIndeterminate READ progressIndeterminate NOTIFY progressChanged)

    Q_PROPERTY(int maxFetchPosts READ maxFetchPosts CONSTANT)
    Q_PROPERTY(int maxBatch READ maxBatch CONSTANT)
    Q_PROPERTY(int minCooldownSec READ minCooldownSec CONSTANT)
    Q_PROPERTY(int maxUiCooldownSec READ maxUiCooldownSec CONSTANT)
    Q_PROPERTY(bool isAndroid READ isAndroid CONSTANT)
    Q_PROPERTY(qreal safeTop READ safeTop NOTIFY safeAreaChanged)
    Q_PROPERTY(qreal safeBottom READ safeBottom NOTIFY safeAreaChanged)
    Q_PROPERTY(qreal safeLeft READ safeLeft NOTIFY safeAreaChanged)
    Q_PROPERTY(qreal safeRight READ safeRight NOTIFY safeAreaChanged)

public:
    explicit AppController(QObject *parent = nullptr);
    ~AppController() override;

    [[nodiscard]] PostListModel *postModel() { return &m_postModel; }
    [[nodiscard]] LockListModel *lockModel() { return &m_lockModel; }
    [[nodiscard]] LogModel *logModel() { return &m_logModel; }

    [[nodiscard]] bool loggedIn() const { return m_loggedIn; }
    [[nodiscard]] bool loggingIn() const { return m_loggingIn; }
    [[nodiscard]] bool webLoginOpen() const { return m_webLoginOpen; }
    [[nodiscard]] bool webLoginAvailable() const;
    [[nodiscard]] bool busy() const { return m_busy; }
    [[nodiscard]] bool cancellable() const { return m_cancellable; }
    [[nodiscard]] bool stopRequested() const { return m_stopRequested; }

    [[nodiscard]] int mode() const { return static_cast<int>(m_mode); }
    void setMode(int newMode);
    [[nodiscard]] QString currentModeLabel() const { return modeLabel(m_mode); }
    [[nodiscard]] QString currentActionLabel() const { return modeActionLabel(m_mode); }
    [[nodiscard]] bool destructiveMode() const { return modeIsDestructive(m_mode); }
    [[nodiscard]] bool canRunAction() const;

    [[nodiscard]] bool dryRun() const { return m_dryRun; }
    void setDryRun(bool value);
    [[nodiscard]] bool safeMode() const { return m_safeMode; }
    void setSafeMode(bool value);
    [[nodiscard]] int cooldownSeconds() const { return m_cooldownSeconds; }
    void setCooldownSeconds(int value);
    [[nodiscard]] QString backupDir() const { return m_backupDir; }
    void setBackupDir(const QString &urlOrPath);
    [[nodiscard]] QStringList lockedIds() const { return m_lockedIds; }
    [[nodiscard]] int lockedCount() const { return static_cast<int>(m_lockedIds.size()); }

    [[nodiscard]] QString statusText() const { return m_statusText; }
    [[nodiscard]] QString cooldownText() const { return m_cooldownText; }
    [[nodiscard]] int progressValue() const { return m_progressValue; }
    [[nodiscard]] int progressMax() const { return m_progressMax; }
    [[nodiscard]] bool progressIndeterminate() const { return m_progressIndeterminate; }

    [[nodiscard]] int maxFetchPosts() const { return config::kMaxFetchPosts; }
    [[nodiscard]] int maxBatch() const { return config::kMaxBatch; }
    [[nodiscard]] int minCooldownSec() const { return config::kMinCooldownSec; }
    [[nodiscard]] int maxUiCooldownSec() const { return config::kUiMaxCooldownSec; }
    [[nodiscard]] bool isAndroid() const;
    [[nodiscard]] qreal safeTop() const { return m_safeTop; }
    [[nodiscard]] qreal safeBottom() const { return m_safeBottom; }
    [[nodiscard]] qreal safeLeft() const { return m_safeLeft; }
    [[nodiscard]] qreal safeRight() const { return m_safeRight; }
    void attachWindow(QWindow *window);

    Q_INVOKABLE void login(const QString &userId, const QString &password);
    Q_INVOKABLE void startWebLogin();
    Q_INVOKABLE void fetchPosts();
    Q_INVOKABLE void exportSelected();
    Q_INVOKABLE void startDelete();
    Q_INVOKABLE void requestStop();
    Q_INVOKABLE void copyUrl(int row);
    Q_INVOKABLE void copyAllLogs();
    Q_INVOKABLE void logMessage(const QString &message);
    Q_INVOKABLE void addLockedIds(const QString &rawInput);
    Q_INVOKABLE void removeLockedId(const QString &id);
    Q_INVOKABLE void toggleLock(const QString &postId);
    Q_INVOKABLE void clearLockedIds();
    Q_INVOKABLE void copyAllLockedIds();
    Q_INVOKABLE void importLockedIdsFromFile(const QString &fileUrlOrPath);
    Q_INVOKABLE void exportLockedIdsToFile(const QString &fileUrlOrPath);

Q_SIGNALS:
    void loggedInChanged();
    void loggingInChanged();
    void webLoginOpenChanged();
    void busyChanged();
    void stopRequestedChanged();
    void modeChanged();
    void actionAvailabilityChanged();
    void dryRunChanged();
    void safeModeChanged();
    void cooldownSecondsChanged();
    void backupDirChanged();
    void lockedIdsChanged();
    void statusTextChanged();
    void cooldownTextChanged();
    void progressChanged();
    void safeAreaChanged();

    void errorOccurred(const QString &title, const QString &message);
    void infoToast(const QString &message);

private:
    void setBusy(bool busy, bool cancellable = true);
    void setStatusText(const QString &text);
    void setCooldownText(const QString &text);
    void setProgress(int value, int max, bool indeterminate);
    void syncLockedIds();
    [[nodiscard]] static QStringList extractLockIdsFromFileBytes(
        const QByteArray &bytes,
        const QString &filePath);

    OrbiClient m_client;
    TimelineFetcher m_fetcher;
    BatchDeleter m_deleter;
    PostListModel m_postModel;
    LockListModel m_lockModel;
    LogModel m_logModel;

    bool m_loggedIn = false;
    bool m_loggingIn = false;
    bool m_webLoginOpen = false;
    bool m_busy = false;
    bool m_cancellable = true;
    bool m_stopRequested = false;

    AppMode m_mode = AppMode::Timeline;
    bool m_dryRun = false;
    bool m_safeMode = false;
    int m_cooldownSeconds = config::kDeleteCooldownSec;
    QString m_backupDir;
    QStringList m_lockedIds;
    QSet<QString> m_lockedIdSet;

    QString m_statusText = QStringLiteral("로그아웃 상태");
    QString m_cooldownText;
    int m_progressValue = 0;
    int m_progressMax = 0;
    bool m_progressIndeterminate = false;
    qreal m_safeTop = 0.0;
    qreal m_safeBottom = 0.0;
    qreal m_safeLeft = 0.0;
    qreal m_safeRight = 0.0;
};

} // namespace orbi

