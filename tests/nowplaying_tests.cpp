#include "nowplaying.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

namespace {
QByteArray icyBlock(QByteArray metadata) {
    const int size = (metadata.size() + 15) / 16;
    metadata.append(QByteArray(size * 16 - metadata.size(), '\0'));
    return QByteArray(8, 'a') + char(size) + metadata;
}

// Real HTTP replies split across writes, on loopback only. No external I/O.
class TestServer : public QTcpServer {
public:
    QList<QByteArray> requests;
    std::function<void(QTcpSocket *, const QByteArray &)> respond;
    TestServer() {
        connect(this, &QTcpServer::newConnection, this, [this] {
            while (auto *socket = nextPendingConnection()) {
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                connect(socket, &QTcpSocket::readyRead, socket, [this, socket] {
                    if (!socket->peek(socket->bytesAvailable()).contains("\r\n\r\n")) return;
                    auto req = socket->readAll();
                    requests.append(req);
                    respond(socket, req);
                });
            }
        });
    }
    QString url(const QString &path) const {
        return QString("http://127.0.0.1:%1%2").arg(serverPort()).arg(path);
    }
    static void send(QTcpSocket *socket, const QByteArray &headers, const QByteArray &body) {
        socket->write("HTTP/1.1 200 OK\r\nConnection: close\r\n" + headers +
                      "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
        socket->disconnectFromHost();
    }
};
}

class NowPlayingTests : public QObject {
    Q_OBJECT
private slots:
    void icyRefreshAndStop() {
        TestServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        QByteArray track = "Artist's Name - First";
        server.respond = [&](QTcpSocket *socket, const QByteArray &req) {
            QVERIFY(req.toLower().contains("icy-metadata: 1"));
            // Start with an empty ICY block, then split the next block's
            // length and text over several reads.
            const auto body = icyBlock({}) + icyBlock("StreamTitle='" + track + "';StreamUrl='';");
            socket->write("HTTP/1.1 200 OK\r\nContent-Type: audio/mpeg\r\nicy-metaint: 8\r\nConnection: close\r\nContent-Length: "
                          + QByteArray::number(body.size()) + "\r\n\r\n" + body.left(18));
            QTimer::singleShot(10, socket, [socket, body] {
                socket->write(body.mid(18, 7));
            });
            QTimer::singleShot(20, socket, [socket, body] {
                socket->write(body.mid(25));
                socket->disconnectFromHost();
            });
        };
        QNetworkAccessManager manager;
        NowPlaying now(&manager, nullptr, 100);
        now.start(QUrl(server.url("/radio")));
        QTRY_COMPARE(now.title(), QString("Artist's Name - First"));
        track = "Björk - Jóga";
        QTRY_COMPARE(now.title(), QString::fromUtf8(track));
        track = QByteArray("Lene Mar\xf8lin - Song");
        QTRY_COMPARE(now.title(), QString::fromLatin1(track));
        now.stop();
        QVERIFY(now.title().isEmpty());
        const auto count = server.requests.size();
        QTest::qWait(500);
        QCOMPARE(server.requests.size(), count);
    }

    void switchDiscardsLateReply() {
        TestServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        server.respond = [](QTcpSocket *socket, const QByteArray &req) {
            const bool old = req.startsWith("GET /old ");
            QTimer::singleShot(old ? 200 : 0, socket, [socket, old] {
                TestServer::send(socket, "icy-metaint: 8\r\n", icyBlock(
                    old ? "StreamTitle='Old track';" : "StreamTitle='New track';"));
            });
        };
        QNetworkAccessManager manager;
        NowPlaying now(&manager);
        now.start(QUrl(server.url("/old")));
        QTRY_COMPARE(server.requests.size(), 1);
        now.start(QUrl(server.url("/new")));
        QTRY_COMPARE(now.title(), QString("New track"));
        QTest::qWait(300);
        QCOMPARE(now.title(), QString("New track"));
        now.stop();
        QVERIFY(now.title().isEmpty());
    }

    void publicPlatform_data() {
        QTest::addColumn<QString>("streamPath");
        QTest::addColumn<QByteArray>("serverHeader");
        QTest::addColumn<QString>("apiPath");
        QTest::addColumn<QByteArray>("fixture");
        QTest::addColumn<QString>("expected");

        QTest::newRow("icecast-single") << QString("/radio") << QByteArray("Icecast 2.4.4")
            << QString("/status-json.xsl") << QByteArray(R"({"icestats":{"source":{"listenurl":"STREAM","artist":"Artist","title":"Song"}}})")
            << QString("Artist - Song");
        QTest::newRow("icecast-multiple") << QString("/radio") << QByteArray("Icecast 2.4.4")
            << QString("/status-json.xsl") << QByteArray(R"({"icestats":{"source":[{"listenurl":"OTHER","title":"Wrong"},{"listenurl":"STREAM","title":"Right"}]}})")
            << QString("Right");
        QTest::newRow("icecast-other-station") << QString("/radio") << QByteArray("Icecast 2.4.4")
            << QString("/status-json.xsl") << QByteArray(R"({"icestats":{"source":{"listenurl":"OTHER","title":"Wrong"}}})")
            << QString();
        QTest::newRow("azuracast") << QString("/listen/radio/main.mp3") << QByteArray("nginx")
            << QString("/api/nowplaying/radio") << QByteArray(R"({"is_online":true,"station":{"listen_url":"OTHER","mounts":[{"url":"STREAM"}]},"now_playing":{"song":{"artist":"Artist","title":"Song"}}})")
            << QString("Artist - Song");
        QTest::newRow("azuracast-offline") << QString("/listen/radio/main.mp3") << QByteArray("nginx")
            << QString("/api/nowplaying/radio") << QByteArray(R"({"is_online":false,"station":{"listen_url":"STREAM"},"now_playing":{"song":{"title":"Stale"}}})")
            << QString();
        QTest::newRow("shoutcast") << QString("/stream/2") << QByteArray("SHOUTcast DNAS/2.6")
            << QString("/stats?sid=2&json=1") << QByteArray(R"({"streamstatus":1,"songtitle":"Artist - Song"})")
            << QString("Artist - Song");
        QTest::newRow("malformed-json") << QString("/radio") << QByteArray("Icecast 2.4.4")
            << QString("/status-json.xsl") << QByteArray("<html>Not JSON</html>") << QString();
        QTest::newRow("unknown-server") << QString("/radio") << QByteArray("nginx")
            << QString() << QByteArray() << QString();
        QTest::newRow("shoutcast-unknown-mount") << QString("/fm4-q1a") << QByteArray("SHOUTcast DNAS/2.6")
            << QString() << QByteArray() << QString();
    }

    void publicPlatform() {
        QFETCH(QString, streamPath);
        QFETCH(QByteArray, serverHeader);
        QFETCH(QString, apiPath);
        QFETCH(QByteArray, fixture);
        QFETCH(QString, expected);
        TestServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        fixture.replace("STREAM", server.url(streamPath).toUtf8());
        fixture.replace("OTHER", server.url("/other").toUtf8());
        server.respond = [&](QTcpSocket *socket, const QByteArray &req) {
            if (req.startsWith("GET " + streamPath.toUtf8() + " ")) {
                TestServer::send(socket, "Server: " + serverHeader + "\r\nContent-Type: audio/mpeg\r\n", "audio");
            } else {
                QVERIFY(!apiPath.isEmpty());
                QVERIFY(req.startsWith("GET " + apiPath.toUtf8() + " "));
                TestServer::send(socket, "Content-Type: application/json\r\n", fixture);
            }
        };
        QNetworkAccessManager manager;
        NowPlaying now(&manager);
        now.start(QUrl(server.url(streamPath)));
        QTRY_COMPARE(server.requests.size(), apiPath.isEmpty() ? 1 : 2);
        if (!expected.isEmpty()) QTRY_COMPARE(now.title(), expected);
        else { QTest::qWait(100); QVERIFY(now.title().isEmpty()); }
        now.stop();
    }
};
QTEST_GUILESS_MAIN(NowPlayingTests)
#include "nowplaying_tests.moc"
