#pragma once

#include <QAbstractListModel>
#include <QStringList>

namespace orbi {

// Timestamped activity log model capped at 5000 entries.
class LogModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Roles {
        LineRole = Qt::UserRole + 1,
    };

    explicit LogModel(QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int count() const { return static_cast<int>(m_lines.size()); }

    Q_INVOKABLE void append(const QString &message);
    Q_INVOKABLE void clear();
    Q_INVOKABLE QString fullText() const;

Q_SIGNALS:
    void countChanged();

private:
    static constexpr int kMaxEntries = 5000;
    QStringList m_lines;
};

} // namespace orbi

