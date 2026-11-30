#include "LockListModel.h"

namespace orbi {

LockListModel::LockListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int LockListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_filteredIds.size());
}

QVariant LockListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_filteredIds.size()) {
        return {};
    }
    if (role == PostIdRole || role == Qt::DisplayRole) {
        return m_filteredIds[index.row()];
    }
    return {};
}

QHash<int, QByteArray> LockListModel::roleNames() const
{
    return {{PostIdRole, "lockId"}};
}

void LockListModel::setFilterText(const QString &text)
{
    const QString trimmed = text.trimmed();
    if (m_filterText == trimmed) {
        return;
    }
    m_filterText = trimmed;
    rebuildFiltered();
    Q_EMIT filterTextChanged();
}

void LockListModel::setIds(const QStringList &ids)
{
    m_allIds = ids;
    rebuildFiltered();
}

void LockListModel::rebuildFiltered()
{
    beginResetModel();
    if (m_filterText.isEmpty()) {
        m_filteredIds = m_allIds;
    } else {
        m_filteredIds.clear();
        for (const QString &id : m_allIds) {
            if (id.contains(m_filterText, Qt::CaseInsensitive)) {
                m_filteredIds.append(id);
            }
        }
    }
    endResetModel();
    Q_EMIT countsChanged();
}

} // namespace orbi

