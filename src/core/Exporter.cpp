#include "Exporter.h"
#include "Config.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace orbi {

QString Exporter::escapeCsvField(const QString &rawField)
{
    // Spreadsheet apps run cells starting with = + - @ (or tab/CR) as formulas.
    // Post titles are user text, so neutralise them with a leading apostrophe.
    QString field = rawField;
    if (!field.isEmpty()) {
        const QChar first = field.front();
        if (first == QLatin1Char('=') || first == QLatin1Char('+') || first == QLatin1Char('-')
            || first == QLatin1Char('@') || first == QLatin1Char('\t') || first == QLatin1Char('\r')) {
            field.prepend(QLatin1Char('\''));
        }
    }

    bool needsQuoting = false;
    for (const QChar ch : field) {
        if (ch == QLatin1Char(',') || ch == QLatin1Char('"')
            || ch == QLatin1Char('\n') || ch == QLatin1Char('\r')) {
            needsQuoting = true;
            break;
        }
    }
    if (!needsQuoting) {
        return field;
    }
    QString escaped = field;
    escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

ExportResult Exporter::exportPosts(
    const QVector<Post> &posts,
    const QString &modeKey,
    const QString &outDir)
{
    if (posts.isEmpty()) {
        return {false, {}, QStringLiteral("내보낼 항목이 없습니다.")};
    }

    const QString dirPath = outDir.isEmpty() ? config::defaultBackupDir() : outDir;
    QDir dir(dirPath);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        return {false, {}, QStringLiteral("백업 폴더를 만들 수 없습니다: %1").arg(dirPath)};
    }

    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    const QString baseStem = QStringLiteral("orbi_backup_%1_%2").arg(modeKey, stamp);

    // Two exports within the same second would otherwise overwrite each other.
    QString stem = baseStem;
    for (int n = 1; QFile::exists(dir.filePath(stem + QStringLiteral(".json")))
                    || QFile::exists(dir.filePath(stem + QStringLiteral(".csv")));
         ++n) {
        stem = QStringLiteral("%1-%2").arg(baseStem).arg(n);
    }

    const QString jsonPath = dir.filePath(stem + QStringLiteral(".json"));
    const QString csvPath = dir.filePath(stem + QStringLiteral(".csv"));

    // 1. JSON (UTF-8, pretty-printed)
    QJsonArray arr;
    for (const Post &p : posts) {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), p.id);
        obj.insert(QStringLiteral("title"), p.title);
        obj.insert(QStringLiteral("url"), p.url);
        obj.insert(QStringLiteral("created_at"), p.createdAt);
        arr.append(obj);
    }

    {
        QFile jsonFile(jsonPath);
        if (!jsonFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            return {false, {}, QStringLiteral("JSON 파일 저장 실패: %1").arg(jsonFile.errorString())};
        }
        const QByteArray bytes = QJsonDocument(arr).toJson(QJsonDocument::Indented);
        if (jsonFile.write(bytes) != bytes.size()) {
            return {false, {}, QStringLiteral("JSON 파일 쓰기 실패: %1").arg(jsonFile.errorString())};
        }
    }

    // 2. CSV (UTF-8 with BOM so Excel renders Korean text cleanly)
    {
        QFile csvFile(csvPath);
        if (!csvFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            return {false, {}, QStringLiteral("CSV 파일 저장 실패: %1").arg(csvFile.errorString())};
        }

        // Write UTF-8 BOM
        static const QByteArray kBom("\xEF\xBB\xBF", 3);
        csvFile.write(kBom);

        QString csvContent;
        csvContent += QStringLiteral("id,title,url,created_at\r\n");
        for (const Post &p : posts) {
            csvContent += escapeCsvField(p.id) + QLatin1Char(',')
                + escapeCsvField(p.title) + QLatin1Char(',')
                + escapeCsvField(p.url) + QLatin1Char(',')
                + escapeCsvField(p.createdAt) + QStringLiteral("\r\n");
        }

        const QByteArray bytes = csvContent.toUtf8();
        if (csvFile.write(bytes) != bytes.size()) {
            return {false, {}, QStringLiteral("CSV 파일 쓰기 실패: %1").arg(csvFile.errorString())};
        }
    }

    return {true, {jsonPath, csvPath}, {}};
}

} // namespace orbi

