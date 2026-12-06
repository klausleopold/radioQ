#include "mpris.h"

#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QSignalSpy>
#include <QEventLoop>
#include <QDBusMetaType>
#include <QTcpServer>
#include <QTcpSocket>
#include <QDataStream>
#include <QTest>

namespace {
const QString path = "/org/mpris/MediaPlayer2";
const QString root = "org.mpris.MediaPlayer2";
const QString player = root + ".Player";
const QString properties = "org.freedesktop.DBus.Properties";
}

class MprisTests : public QObject {
    Q_OBJECT
signals:
    void propertyUpdate(const QString &interface, const QVariantMap &changed, const QStringList &invalidated);
private slots:
    void controlsAndMetadata() {
        // An isolated bus (CTest uses dbus-run-session). No user settings or
        // public station servers are involved.
        Backend backend(nullptr, false);
        // Serve a silent PCM WAV instead of using any external station.
        QByteArray wav;
        QDataStream data(&wav, QIODevice::WriteOnly);
        data.setByteOrder(QDataStream::LittleEndian);
        const quint32 bytes = 8000 * 2 * 60;
        data.writeRawData("RIFF", 4); data << quint32(36 + bytes);
        data.writeRawData("WAVEfmt ", 8);
        data << quint32(16) << quint16(1) << quint16(1) << quint32(8000)
             << quint32(16000) << quint16(2) << quint16(16);
        data.writeRawData("data", 4); data << bytes;
        wav.append(QByteArray(bytes, '\0'));
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server, &QTcpServer::newConnection, this, [&] {
            while (auto *socket = server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, socket, [socket, &wav] {
                    if (!socket->peek(socket->bytesAvailable()).contains("\r\n\r\n")) return;
                    socket->readAll();
                    socket->write("HTTP/1.1 200 OK\r\nContent-Type: audio/wav\r\nContent-Length: "
                                  + QByteArray::number(wav.size()) + "\r\nConnection: close\r\n\r\n" + wav);
                    socket->disconnectFromHost();
                });
            }
        });
        const QString base = QString("http://127.0.0.1:%1/").arg(server.serverPort());
        backend.addStation("Second", base + "second");
        backend.addStation("First", base + "first");
        Mpris bridge(backend);
        QCOMPARE(bridge.serviceName(), root + ".radioq");
        auto client = QDBusConnection::connectToBus(QDBusConnection::SessionBus, "radioq-test-client");
        QVERIFY(client.isConnected());
        QVERIFY(client.connect(bridge.serviceName(), path, properties, "PropertiesChanged",
                               this, SIGNAL(propertyUpdate(QString,QVariantMap,QStringList))));
        QSignalSpy updates(this, &MprisTests::propertyUpdate);
        auto request = [&](const QString &iface, const QString &method, const QVariantList &args = {}) {
            auto msg = QDBusMessage::createMethodCall(bridge.serviceName(), path, iface, method);
            msg.setArguments(args);
            QDBusPendingCallWatcher call(client.asyncCall(msg, 2000));
            QEventLoop loop;
            connect(&call, &QDBusPendingCallWatcher::finished, &loop, &QEventLoop::quit);
            if (!call.isFinished()) loop.exec();
            return call.reply();
        };
        auto get = [&](const QString &iface, const QString &key) {
            const auto reply = request(properties, "Get", {iface, key});
            return reply.arguments().value(0).value<QDBusVariant>().variant();
        };
        QCOMPARE(get(root, "Identity").toString(), QString("radioQ"));
        QCOMPARE(get(root, "DesktopEntry").toString(), QString("radioq"));
        QCOMPARE(get(player, "PlaybackStatus").toString(), QString("Stopped"));
        QCOMPARE(get(player, "CanSeek"), QVariant(false));
        QCOMPARE(get(player, "CanPlay"), QVariant(true));
        QSignalSpy raise(&bridge, &Mpris::raiseRequested);
        QCOMPARE(request(root, "Raise").type(), QDBusMessage::ReplyMessage);
        QCOMPARE(raise.count(), 1);
        QCOMPARE(request(properties, "Set", {player, "Volume", QVariant::fromValue(QDBusVariant(0.25))}).type(),
                 QDBusMessage::ReplyMessage);
        QCOMPARE(backend.volume(), 0.25);
        QTRY_VERIFY(!updates.isEmpty());
        QCOMPARE(updates.last().at(0).toString(), player);
        QCOMPARE(updates.last().at(1).toMap().value("Volume").toDouble(), 0.25);
        QCOMPARE(request(player, "Play").type(), QDBusMessage::ReplyMessage);
        QCOMPARE(backend.current().value("name").toString(), QString("First"));
        auto metadata = qdbus_cast<QVariantMap>(get(player, "Metadata"));
        QCOMPARE(metadata.value("xesam:title").toString(), QString("First"));
        QVERIFY(metadata.value("mpris:trackid").value<QDBusObjectPath>().path().startsWith("/org/radioq/Station/"));
        QTRY_VERIFY_WITH_TIMEOUT(backend.playing(), 5000);
        QCOMPARE(get(player, "PlaybackStatus").toString(), QString("Playing"));
        QCOMPARE(request(player, "Pause").type(), QDBusMessage::ReplyMessage);
        QCOMPARE(get(player, "PlaybackStatus").toString(), QString("Paused"));
        QCOMPARE(request(player, "PlayPause").type(), QDBusMessage::ReplyMessage);
        QTRY_VERIFY_WITH_TIMEOUT(backend.playing(), 5000);
        QCOMPARE(get(player, "PlaybackStatus").toString(), QString("Playing"));
        QCOMPARE(get(player, "CanGoNext"), QVariant(true));
        QCOMPARE(get(player, "CanGoPrevious"), QVariant(false));
        // Browsing a different list must not change the playback queue.
        backend.browse(0, "First", {});
        QCOMPARE(request(player, "Next").type(), QDBusMessage::ReplyMessage);
        QCOMPARE(backend.current().value("name").toString(), QString("Second"));
        QCOMPARE(get(player, "CanGoNext"), QVariant(false));
        QCOMPARE(get(player, "CanGoPrevious"), QVariant(true));
        QCOMPARE(request(player, "Next").type(), QDBusMessage::ReplyMessage);
        QCOMPARE(backend.current().value("name").toString(), QString("Second"));
        QCOMPARE(request(player, "Previous").type(), QDBusMessage::ReplyMessage);
        QCOMPARE(backend.current().value("name").toString(), QString("First"));
        QCOMPARE(request(player, "Stop").type(), QDBusMessage::ReplyMessage);
        QCOMPARE(get(player, "PlaybackStatus").toString(), QString("Stopped"));
        QDBusConnection::disconnectFromBus("radioq-test-client");
    }
};
QTEST_GUILESS_MAIN(MprisTests)
#include "mpris_tests.moc"
