#include "core/Exporter.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

using namespace orbi;

class TestExporter : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void rejectsEmptySelection()
    {
        QTemporaryDir dir;
        const ExportResult res = Exporter::exportPosts({}, QStringLiteral("export_posts"), dir.path());
        QVERIFY(!res.ok);
        QVERIFY(res.paths.isEmpty());
    }

    void writesUtf8JsonAndBomCsvWithRfc4180Escaping()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QVector<Post> rows = {
            {QStringLiteral("00079186801"),
             QStringLiteral("한글 제목, \"따옴표\"\n줄바꿈"),
             QStringLiteral("https://orbi.kr/00079186801/test"),
             QStringLiteral("2026-08-18 22:43:04")},
        };

        const ExportResult res = Exporter::exportPosts(rows, QStringLiteral("export_posts"), dir.path());
        QVERIFY2(res.ok, qPrintable(res.error));
        QCOMPARE(res.paths.size(), 2);

        // Verify JSON
        QFile jsonFile(res.paths[0]);
        QVERIFY(jsonFile.open(QIODevice::ReadOnly));
        const QJsonDocument doc = QJsonDocument::fromJson(jsonFile.readAll());
        QVERIFY(doc.isArray());
        const QJsonArray arr = doc.array();
        QCOMPARE(arr.size(), 1);
        const QJsonObject obj = arr.at(0).toObject();
        QCOMPARE(obj.value(QStringLiteral("id")).toString(), rows[0].id);
        QCOMPARE(obj.value(QStringLiteral("title")).toString(), rows[0].title);
        QCOMPARE(obj.value(QStringLiteral("url")).toString(), rows[0].url);
        QCOMPARE(obj.value(QStringLiteral("created_at")).toString(), rows[0].createdAt);

        // Verify CSV UTF-8 BOM and RFC 4180 quoting
        QFile csvFile(res.paths[1]);
        QVERIFY(csvFile.open(QIODevice::ReadOnly));
        const QByteArray raw = csvFile.readAll();
        QVERIFY(raw.startsWith(QByteArray("\xEF\xBB\xBF", 3)));
        const QString csvText = QString::fromUtf8(raw.mid(3));
        QVERIFY(csvText.startsWith(QStringLiteral("id,title,url,created_at\r\n")));
        QVERIFY(csvText.contains(QStringLiteral("\"한글 제목, \"\"따옴표\"\"\n줄바꿈\"")));
    }

    void sameSecondExportsDoNotOverwrite()
    {
        QTemporaryDir dir;
        const QVector<Post> a = {{QStringLiteral("00000000001"), QStringLiteral("a"), {}, {}}};
        const QVector<Post> b = {{QStringLiteral("00000000002"), QStringLiteral("b"), {}, {}}};
        const ExportResult r1 = Exporter::exportPosts(a, QStringLiteral("export_posts"), dir.path());
        const ExportResult r2 = Exporter::exportPosts(b, QStringLiteral("export_posts"), dir.path());
        QVERIFY(r1.ok && r2.ok);
        QVERIFY(r1.paths[0] != r2.paths[0]);
        QVERIFY(r1.paths[1] != r2.paths[1]);
        QFile f(r1.paths[0]);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(f.readAll().contains("00000000001"));
    }

    void neutralisesSpreadsheetFormulaTitles()
    {
        QCOMPARE(Exporter::escapeCsvField(QStringLiteral("=HYPERLINK(\"x\")")),
                 QStringLiteral("\"'=HYPERLINK(\"\"x\"\")\""));
        QCOMPARE(Exporter::escapeCsvField(QStringLiteral("+1")), QStringLiteral("'+1"));
        QCOMPARE(Exporter::escapeCsvField(QStringLiteral("-2")), QStringLiteral("'-2"));
        QCOMPARE(Exporter::escapeCsvField(QStringLiteral("@SUM(A1)")), QStringLiteral("'@SUM(A1)"));
        QCOMPARE(Exporter::escapeCsvField(QStringLiteral("00079186801")), QStringLiteral("00079186801"));
        QCOMPARE(Exporter::escapeCsvField(QStringLiteral("수능 후기")), QStringLiteral("수능 후기"));
    }
};

QTEST_GUILESS_MAIN(TestExporter)
#include "test_exporter.moc"

