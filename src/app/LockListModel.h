#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QStringList>

namespace orbi {

// Virtualized, filterable list model for locked post IDs (scales cleanly to 10,000+ entries).
class LockListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    Q_PROPERTY(int count READ count NOTIFY countsChanged)
    Q_PROPERTY(QString filterText READ filterText WRITE setFilterText NOTIFY filterTextChanged)

public:
    enum Roles {
        PostIdRole = Qt::UserRole + 1,
    };

    explicit LockListModel(QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int totalCount() const { return static_cast<int>(m_allIds.size()); }
    [[nodiscard]] int count() const { return static_cast<int>(m_filteredIds.size()); }
    [[nodiscard]] QString filterText() const { return m_filterText; }

    void setFilterText(const QString &text);
    void setIds(const QStringList &ids);

Q_SIGNALS:
    void countsChanged();
    void filterTextChanged();

private:
    void rebuildFiltered();

    QStringList m_allIds;
    QStringList m_filteredIds;
    QString m_filterText;
};

} // namespace orbi

