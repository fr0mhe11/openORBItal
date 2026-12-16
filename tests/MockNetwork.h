#pragma once

#include <QByteArray>
#include <QMap>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>
#include <QVector>

#include <functional>

namespace orbi::test {

struct MockResponse {
    int statusCode = 200;
    QByteArray body;
    QMap<QByteArray, QByteArray> headers;
    QNetworkReply::NetworkError networkError = QNetworkReply::NoError;
    QString errorString;
    QUrl finalUrl; // set to simulate where QNAM ended up after following redirects
};

struct RecordedRequest {
    QNetworkAccessManager::Operation op;
    QNetworkRequest request;
    QByteArray body;
};

class MockReply : public QNetworkReply {
    Q_OBJECT
public:
    MockReply(
        QNetworkAccessManager::Operation op,
        const QNetworkRequest &req,
        const MockResponse &resp,
        QObject *parent = nullptr)
        : QNetworkReply(parent)
        , m_data(resp.body)
    {
        setOperation(op);
        setRequest(req);
        setUrl(resp.finalUrl.isValid() ? resp.finalUrl : req.url());

        if (resp.statusCode > 0) {
            setAttribute(QNetworkRequest::HttpStatusCodeAttribute, resp.statusCode);
        }
        for (auto it = resp.headers.cbegin(); it != resp.headers.cend(); ++it) {
            setRawHeader(it.key(), it.value());
        }

        if (resp.networkError != QNetworkReply::NoError) {
            setError(resp.networkError, resp.errorString.isEmpty() ? QStringLiteral("mock error") : resp.errorString);
        } else if (resp.statusCode >= 400) {
            setError(QNetworkReply::ProtocolInvalidOperationError,
                     QStringLiteral("HTTP %1").arg(resp.statusCode));
        }

        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
        QTimer::singleShot(0, this, [this]() {
            Q_EMIT readyRead();
            Q_EMIT finished();
        });
    }

    void abort() override {}
    qint64 bytesAvailable() const override
    {
        return (m_data.size() - m_offset) + QNetworkReply::bytesAvailable();
    }

protected:
    qint64 readData(char *data, qint64 maxSize) override
    {
        if (m_offset >= m_data.size()) {
            return -1;
        }
        const qint64 count = qMin(maxSize, static_cast<qint64>(m_data.size() - m_offset));
        std::memcpy(data, m_data.constData() + m_offset, static_cast<size_t>(count));
        m_offset += count;
        return count;
    }

private:
    QByteArray m_data;
    qint64 m_offset = 0;
};

class MockNetworkAccessManager : public QNetworkAccessManager {
    Q_OBJECT
public:
    using Handler = std::function<MockResponse(const RecordedRequest &)>;

    explicit MockNetworkAccessManager(Handler handler, QObject *parent = nullptr)
        : QNetworkAccessManager(parent)
        , m_handler(std::move(handler))
    {
    }

    QVector<RecordedRequest> recorded;

protected:
    QNetworkReply *createRequest(
        Operation op,
        const QNetworkRequest &request,
        QIODevice *outgoingData = nullptr) override
    {
        QByteArray body;
        if (outgoingData) {
            body = outgoingData->readAll();
        }
        RecordedRequest rec{op, request, body};
        recorded.append(rec);
        const MockResponse resp = m_handler ? m_handler(rec) : MockResponse{};
        return new MockReply(op, request, resp, this);
    }

private:
    Handler m_handler;
};

} // namespace orbi::test

