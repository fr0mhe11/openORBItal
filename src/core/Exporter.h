#pragma once

#include "Models.h"

#include <QString>
#include <QStringList>
#include <QVector>

namespace orbi {

struct ExportResult {
    bool ok = false;
    QStringList paths;
    QString error;
};

// Writes selected posts to both UTF-8 JSON and UTF-8 BOM CSV (Excel Korean compatible).
class Exporter {
public:
    static ExportResult exportPosts(
        const QVector<Post> &posts,
        const QString &modeKey,
        const QString &outDir = {});

    static QString escapeCsvField(const QString &field);
};

} // namespace orbi

