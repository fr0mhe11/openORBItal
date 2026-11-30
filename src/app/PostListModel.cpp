#include "PostListModel.h"
#include "core/Config.h"
#include "core/Selectors.h"

#include <algorithm>

namespace orbi {

PostListModel::PostListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int PostListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_rows.size());
}

QVariant PostListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size()) {
        return {};
    }

    const int row = index.row();
    const Post &post = m_rows[row];
    const ActionStatus status = m_status.value(row, ActionStatus::None);

    switch (role) {
    case PostIdRole:
        return post.id;
    case TitleRole:
        return post.title;
    case UrlRole:
        return post.url;
    case CreatedAtRole:
        return post.createdAt;
    case CheckedRole:
        return m_checked.contains(row);
    case StatusRole:
        return static_cast<int>(status);
    case StatusTextRole:
        return statusToString(status);
    case IsDeletedRole:
        return status == ActionStatus::Deleted;
    case IsLockedRole:
        return isRowLocked(row);
    case RowNumberRole:
        return row + 1;
    default:
        return {};
    }
}

bool PostListModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || role != CheckedRole) {
        return false;
    }
    return setRowChecked(index.row(), value.toBool());
}

QHash<int, QByteArray> PostListModel::roleNames() const
{
    return {
        {PostIdRole, "postId"},
        {TitleRole, "title"},
        {UrlRole, "url"},
        {CreatedAtRole, "createdAt"},
        {CheckedRole, "isChecked"},
        {StatusRole, "status"},
        {StatusTextRole, "statusText"},
        {IsDeletedRole, "isDeleted"},
        {IsLockedRole, "isLocked"},
        {RowNumberRole, "rowNumber"},
    };
}

bool PostListModel::isRowLocked(int row) const
{
    if (row < 0 || row >= m_rows.size()) {
        return false;
    }
    return m_lockedIds.contains(selectors::unpadded(m_rows[row].id));
}

bool PostListModel::isRowSelectable(int row) const
{
    if (row < 0 || row >= m_rows.size()) {
        return false;
    }
    if (m_status.value(row, ActionStatus::None) == ActionStatus::Deleted) {
        return false;
    }
    if (m_lockBlocksSelection && isRowLocked(row)) {
        return false;
    }
    return true;
}

bool PostListModel::allSelected() const
{
    if (m_rows.isEmpty()) {
        return false;
    }
    int selectable = 0;
    for (int i = 0; i < m_rows.size(); ++i) {
        if (isRowSelectable(i)) {
            ++selectable;
        }
    }
    if (selectable == 0) {
        return false;
    }
    return m_checked.size() == std::min(selectable, config::kMaxBatch);
}

void PostListModel::setRows(const QVector<Post> &rows)
{
    beginResetModel();
    m_rows = rows;
    m_checked.clear();
    m_status.clear();
    endResetModel();

    Q_EMIT countChanged();
    Q_EMIT selectionChanged(0);
}

QVector<Post> PostListModel::checkedPosts() const
{
    QVector<int> indices(m_checked.cbegin(), m_checked.cend());
    std::sort(indices.begin(), indices.end());

    QVector<Post> result;
    result.reserve(indices.size());
    for (int idx : indices) {
        if (idx >= 0 && idx < m_rows.size()) {
            result.append(m_rows[idx]);
        }
    }
    return result;
}

bool PostListModel::setRowChecked(int row, bool checked)
{
    if (row < 0 || row >= m_rows.size()) {
        return false;
    }
    if (!isRowSelectable(row)) {
        return false;
    }

    if (checked) {
        if (m_checked.contains(row)) {
            return true;
        }
        if (m_checked.size() >= config::kMaxBatch) {
            Q_EMIT capReached(config::kMaxBatch);
            return false;
        }
        m_checked.insert(row);
    } else {
        if (!m_checked.remove(row)) {
            return true;
        }
    }

    const QModelIndex idx = index(row, 0);
    Q_EMIT dataChanged(idx, idx, {CheckedRole});
    Q_EMIT selectionChanged(static_cast<int>(m_checked.size()));
    return true;
}

void PostListModel::toggleChecked(int row)
{
    if (row < 0 || row >= m_rows.size()) {
        return;
    }
    setRowChecked(row, !m_checked.contains(row));
}

void PostListModel::setAllChecked(bool checked)
{
    beginResetModel();
    if (!checked) {
        m_checked.clear();
    } else {
        m_checked.clear();
        int selectableCount = 0;
        for (int i = 0; i < m_rows.size(); ++i) {
            if (!isRowSelectable(i)) {
                continue;
            }
            ++selectableCount;
            if (m_checked.size() < config::kMaxBatch) {
                m_checked.insert(i);
            }
        }
        if (selectableCount > config::kMaxBatch) {
            Q_EMIT capReached(config::kMaxBatch);
        }
    }
    endResetModel();
    Q_EMIT selectionChanged(static_cast<int>(m_checked.size()));
}

QString PostListModel::urlAt(int row) const
{
    if (row < 0 || row >= m_rows.size()) {
        return {};
    }
    return m_rows[row].url;
}

void PostListModel::markStatus(const QString &postId, ActionStatus status)
{
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows[i].id == postId) {
            m_status.insert(i, status);
            if (status == ActionStatus::Deleted) {
                m_checked.remove(i);
            }
            const QModelIndex idx = index(i, 0);
            Q_EMIT dataChanged(idx, idx, {CheckedRole, StatusRole, StatusTextRole, IsDeletedRole});
            Q_EMIT selectionChanged(static_cast<int>(m_checked.size()));
            return;
        }
    }
}

void PostListModel::setLockedIds(const QSet<QString> &unpaddedIds)
{
    m_lockedIds = unpaddedIds;
    bool selectionModified = false;
    if (m_lockBlocksSelection) {
        for (int i = 0; i < m_rows.size(); ++i) {
            if (isRowLocked(i) && m_checked.remove(i)) {
                selectionModified = true;
            }
        }
    }
    if (!m_rows.isEmpty()) {
        Q_EMIT dataChanged(
            index(0, 0),
            index(static_cast<int>(m_rows.size()) - 1, 0),
            {IsLockedRole, CheckedRole});
    }
    if (selectionModified) {
        Q_EMIT selectionChanged(static_cast<int>(m_checked.size()));
    }
}

void PostListModel::setLockBlockingSelection(bool block)
{
    if (m_lockBlocksSelection == block) {
        return;
    }
    m_lockBlocksSelection = block;
    bool selectionModified = false;
    if (m_lockBlocksSelection) {
        for (int i = 0; i < m_rows.size(); ++i) {
            if (isRowLocked(i) && m_checked.remove(i)) {
                selectionModified = true;
            }
        }
    }
    if (!m_rows.isEmpty()) {
        Q_EMIT dataChanged(
            index(0, 0),
            index(static_cast<int>(m_rows.size()) - 1, 0),
            {CheckedRole});
    }
    if (selectionModified) {
        Q_EMIT selectionChanged(static_cast<int>(m_checked.size()));
    }
}

} // namespace orbi

