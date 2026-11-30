#include "LogModel.h"

#include <QTime>

namespace orbi {

LogModel::LogModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int LogModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_lines.size());
}

QVariant LogModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_lines.size()) {
        return {};
    }
    if (role == LineRole || role == Qt::DisplayRole) {
        return m_lines[index.row()];
    }
    return {};
}

QHash<int, QByteArray> LogModel::roleNames() const
{
    return {{LineRole, "line"}};
}

void LogModel::append(const QString &message)
{
    if (m_lines.size() >= kMaxEntries) {
        beginRemoveRows(QModelIndex(), 0, 0);
        m_lines.removeFirst();
        endRemoveRows();
    }

    const QString stamp = QTime::currentTime().toString(QStringLiteral("HH:mm:ss"));
    const QString formatted = QStringLiteral("[%1] %2").arg(stamp, message);

    const int pos = static_cast<int>(m_lines.size());
    beginInsertRows(QModelIndex(), pos, pos);
    m_lines.append(formatted);
    endInsertRows();

    Q_EMIT countChanged();
}

void LogModel::clear()
{
    if (m_lines.isEmpty()) {
        return;
    }
    beginResetModel();
    m_lines.clear();
    endResetModel();
    Q_EMIT countChanged();
}

QString LogModel::fullText() const
{
    return m_lines.join(QLatin1Char('\n'));
}

} // namespace orbi

