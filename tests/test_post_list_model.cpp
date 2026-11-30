#include "app/PostListModel.h"
#include "core/Config.h"

#include <QSignalSpy>
#include <QtTest>

using namespace orbi;

class TestPostListModel : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void enforcesMaxBatchCapAndDeletedStatus()
    {
        PostListModel model;
        QVector<Post> rows;
        const int total = config::kMaxBatch + 5;
        rows.reserve(total);
        for (int i = 0; i < total; ++i) {
            rows.append({
                QStringLiteral("%1").arg(i + 1, 11, 10, QLatin1Char('0')),
                QStringLiteral("글 %1").arg(i + 1),
                QStringLiteral("https://orbi.kr/%1").arg(i + 1, 11, 10, QLatin1Char('0')),
                QStringLiteral("2026-08-18 10:00:00"),
            });
        }
        model.setRows(rows);
        QCOMPARE(model.count(), total);
        QCOMPARE(model.selectedCount(), 0);

        QSignalSpy capSpy(&model, &PostListModel::capReached);
        model.setAllChecked(true);
        QCOMPARE(model.selectedCount(), config::kMaxBatch);
        QCOMPARE(capSpy.count(), 1);
        QCOMPARE(capSpy.takeFirst().at(0).toInt(), config::kMaxBatch);

        // Checking one more beyond cap must fail and emit capReached
        QVERIFY(!model.setRowChecked(config::kMaxBatch, true));
        QCOMPARE(model.selectedCount(), config::kMaxBatch);
        QCOMPARE(capSpy.count(), 1);

        // Marking row 0 as Deleted must uncheck it and disable future re-checking
        model.markStatus(rows[0].id, ActionStatus::Deleted);
        QCOMPARE(model.selectedCount(), config::kMaxBatch - 1);
        QCOMPARE(model.data(model.index(0, 0), PostListModel::IsDeletedRole).toBool(), true);
        QCOMPARE(model.data(model.index(0, 0), PostListModel::CheckedRole).toBool(), false);
        QVERIFY(!model.setRowChecked(0, true));

        // Unselect all
        model.setAllChecked(false);
        QCOMPARE(model.selectedCount(), 0);
    }

    void lockedRowsCannotBeSelectedInDeleteMode()
    {
        PostListModel model;
        const QVector<Post> rows = {
            {QStringLiteral("00080577654"), QStringLiteral("잠금 글"), QStringLiteral("https://orbi.kr/00080577654"), {}},
            {QStringLiteral("00080577655"), QStringLiteral("일반 글"), QStringLiteral("https://orbi.kr/00080577655"), {}},
        };
        model.setRows(rows);
        model.setLockedIds({QStringLiteral("80577654")});

        // Backup mode (lock does not block selection)
        model.setLockBlockingSelection(false);
        QCOMPARE(model.data(model.index(0, 0), PostListModel::IsLockedRole).toBool(), true);
        QVERIFY(model.setRowChecked(0, true));
        QCOMPARE(model.selectedCount(), 1);

        // Switching to delete mode immediately unchecks locked row and blocks re-checking
        model.setLockBlockingSelection(true);
        QCOMPARE(model.selectedCount(), 0);
        QVERIFY(!model.setRowChecked(0, true));

        // Select all skips locked row
        model.setAllChecked(true);
        QCOMPARE(model.selectedCount(), 1);
        QCOMPARE(model.checkedPosts().size(), 1);
        QCOMPARE(model.checkedPosts()[0].id, QStringLiteral("00080577655"));
    }
};

QTEST_GUILESS_MAIN(TestPostListModel)
#include "test_post_list_model.moc"

