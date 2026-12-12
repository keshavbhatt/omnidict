#pragma once

#include "core/bundle.h"
#include "services/lookup_service.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QUrl>

#include <zstd.h>

/// A catalogue, its server and installed dictionaries for the GUI tests.
namespace omnidict::tests {

using namespace Qt::StringLiterals;
using omnidict::core::Bundle;
using omnidict::services::DictionaryInfo;

inline QByteArray zstdCompress(const QByteArray& data)
{
    const size_t bound = ZSTD_compressBound(static_cast<size_t>(data.size()));
    QByteArray out(static_cast<qsizetype>(bound), '\0');
    const size_t written =
        ZSTD_compress(out.data(), bound, data.constData(), static_cast<size_t>(data.size()), 3);
    if (ZSTD_isError(written) != 0U) {
        return {};
    }
    out.resize(static_cast<qsizetype>(written));
    return out;
}

/// A tiny single-threaded HTTP/1.1 server, trimmed from tst_dictionary_manager.cpp's:
/// enough to serve a `catalog.json` and a plain `.odict` body. 127.0.0.1 only.
class TestHttpServer : public QObject
{
    Q_OBJECT

public:
    explicit TestHttpServer(QObject* parent = nullptr)
        : QObject(parent)
    {
        connect(&m_server, &QTcpServer::newConnection, this, &TestHttpServer::acceptConnections);
        const bool listening = m_server.listen(QHostAddress::LocalHost);
        Q_ASSERT(listening);
    }

    /// Answers with a body and stops halfway, as a slow or cut connection does.
    void addStallingRoute(const QString& path, const QByteArray& body)
    {
        m_routes.insert(path, body);
        m_stalling.insert(path);
    }
    void addRoute(const QString& path, const QByteArray& body) { m_routes.insert(path, body); }

    [[nodiscard]] QUrl urlFor(const QString& path) const
    {
        QUrl url;
        url.setScheme(u"http"_s);
        url.setHost(u"127.0.0.1"_s);
        url.setPort(m_server.serverPort());
        url.setPath(path);
        return url;
    }

private Q_SLOTS:
    void acceptConnections()
    {
        while (m_server.hasPendingConnections()) {
            QTcpSocket* socket = m_server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] { handleReadyRead(socket); });
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        }
    }

private:
    void handleReadyRead(QTcpSocket* socket)
    {
        QByteArray& buffer = m_buffers[socket];
        buffer += socket->readAll();
        const qsizetype headerEnd = buffer.indexOf("\r\n\r\n");
        if (headerEnd < 0) {
            return;
        }
        const QByteArray header = buffer.left(headerEnd);
        m_buffers.remove(socket);

        QString path;
        const QList<QByteArray> lines = header.split('\n');
        if (!lines.isEmpty()) {
            const QList<QByteArray> requestLine = lines.first().trimmed().split(' ');
            if (requestLine.size() >= 2) {
                path = QString::fromLatin1(requestLine.at(1));
            }
        }
        if (!m_routes.contains(path)) {
            socket->write("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
            socket->flush();
            socket->disconnectFromHost();
            return;
        }
        const QByteArray body = m_routes.value(path);
        QByteArray head = "HTTP/1.1 200 OK\r\n";
        head += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
        head += "Connection: close\r\n\r\n";
        socket->write(head);
        if (m_stalling.contains(path)) {
            socket->write(body.left(body.size() / 2));
            socket->flush();
            return;
        }
        socket->write(body);
        socket->flush();
        socket->disconnectFromHost();
    }

    QTcpServer m_server;
    QHash<QString, QByteArray> m_routes;
    QSet<QString> m_stalling;
    QHash<QTcpSocket*, QByteArray> m_buffers;
};

inline QJsonObject manifest(const QString& dictId, const QString& name, const QString& version,
                            const QString& sourceLang, const QString& targetLang, const QString& publisher,
                            const QString& url, const QByteArray& compressedBody, qint64 sizeInstalled = 0,
                            const QString& converter = {}, qint64 entryCount = 1)
{
    QJsonObject object{
        {u"dict_id"_s, dictId},
        {u"name"_s, name},
        {u"source_lang"_s, sourceLang},
        {u"target_lang"_s, targetLang},
        {u"kind"_s, u"bilingual"_s},
        {u"version"_s, version},
        {u"schema_version"_s, Bundle::kSupportedSchemaVersion},
        {u"publisher"_s, publisher},
        {u"license"_s, u"CC-BY-SA-4.0"_s},
        {u"license_url"_s, u"https://creativecommons.org/licenses/by-sa/4.0/"_s},
        {u"attribution"_s, u"test fixture"_s},
        {u"entry_count"_s, entryCount},
        {u"size_compressed"_s, static_cast<qint64>(compressedBody.size())},
        {u"size_installed"_s, sizeInstalled},
        {u"sha256"_s,
         QString::fromLatin1(QCryptographicHash::hash(compressedBody, QCryptographicHash::Sha256).toHex())},
        {u"url"_s, url},
        {u"built_at"_s, u"2026-09-27T00:00:00Z"_s},
    };
    if (!converter.isEmpty()) {
        object.insert(u"source"_s, QJsonObject{{u"converter"_s, converter}});
    }
    return object;
}

inline QByteArray catalogJson(const QJsonArray& dictionaries)
{
    const QJsonObject root{
        {u"catalog_version"_s, 1},
        {u"generated_at"_s, u"2026-09-27T00:00:00Z"_s},
        {u"dictionaries"_s, dictionaries},
    };
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

inline DictionaryInfo makeInstalled(const QString& dictId, const QString& name, const QString& version,
                                    const QString& path, const QString& publisher = u"Wiktionary"_s)
{
    DictionaryInfo info;
    info.dictId = dictId;
    info.name = name;
    info.attribution = u"test fixture"_s;
    info.license = u"CC-BY-SA-4.0"_s;
    info.version = version;
    info.entryCount = 1000;
    info.publisher = publisher;
    info.sourceLang = u"es"_s;
    info.targetLang = u"en"_s;
    info.path = path;
    return info;
}

/// Writes `bytes` bytes of filler so QFileInfo(path).size() reports something.
inline void writeDummyFile(const QString& path, qint64 bytes = 4096)
{
    QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArray(static_cast<qsizetype>(bytes), 'x'));
}

} // namespace omnidict::tests
