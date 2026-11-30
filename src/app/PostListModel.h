#pragma once

#include "core/Models.h"

#include <QAbstractListModel>
#include <QHash>
#include <QSet>
#include <QVector>

namespace orbi {

// List model for QML/Kirigami views with MAX_BATCH selection cap and per-row status tracking.
class PostListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)
    Q_PROPERTY(bool allSelected READ allSelected NOTIFY selectionChanged)

public:
    enum Roles {
        PostIdRole = Qt::UserRole + 1,
        TitleRole,
        UrlRole,
        CreatedAtRole,
        CheckedRole,
        StatusRole,
        StatusTextRole,
        IsDeletedRole,
        IsLockedRole,
        RowNumberRole,
    };
    Q_ENUM(Roles)

    explicit PostListModel(QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int count() const { return static_cast<int>(m_rows.size()); }
    [[nodiscard]] int selectedCount() const { return static_cast<int>(m_checked.size()); }
    [[nodiscard]] bool allSelected() const;

    void setRows(const QVector<Post> &rows);
    [[nodiscard]] QVector<Post> rows() const { return m_rows; }
    [[nodiscard]] QVector<Post> checkedPosts() const;

    Q_INVOKABLE bool setRowChecked(int row, bool checked);
    Q_INVOKABLE void toggleChecked(int row);
    Q_INVOKABLE void setAllChecked(bool checked);
    Q_INVOKABLE QString urlAt(int row) const;

    void markStatus(const QString &postId, ActionStatus status);
    void setLockedIds(const QSet<QString> &unpaddedIds);
    void setLockBlockingSelection(bool block);
    [[nodiscard]] bool isRowLocked(int row) const;

Q_SIGNALS:
    void countChanged();
    void selectionChanged(int selectedCount);
    void capReached(int cap);

private:
    [[nodiscard]] bool isRowSelectable(int row) const;

    QVector<Post> m_rows;
    QSet<int> m_checked;
    QHash<int, ActionStatus> m_status;
    QSet<QString> m_lockedIds;
    bool m_lockBlocksSelection = false;
};

} // namespace orbi

