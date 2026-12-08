#include "commands.h"
#include "backend.h"
#include "profile.h"
#include <QLocalSocket>
#include <QJsonDocument>
#include <QJsonArray>
#include <QTimer>
#include <cmath>

namespace {
QJsonObject success(const QJsonValue &data = QJsonObject{}) {
    return {{"version",1},{"ok",true},{"exitCode",0},{"data",data}};
}
QJsonArray stations(Backend &backend, const QVariantList &entries) {
    QJsonArray result;
    for (const auto &item : entries) {
        auto entry = item.toMap();
        entry["id"] = backend.stationId(entry);
        result.append(QJsonObject::fromVariantMap(entry));
    }
    return result;
}
}
QJsonObject commandError(int code, const QString &message) {
    return {{"version",1},{"ok",false},{"exitCode",code},{"error",QJsonObject{{"message",message}}}};
}
QJsonObject executeCommand(Backend &b, const QStringList &args) {
    const auto cmd = args.value(0);
    if (cmd == "status" && args.size() == 1) {
        auto station = b.current();
        if (!station.isEmpty()) station["id"] = b.stationId(station);
        return success(QJsonObject{{"playing",b.playing()},{"paused",b.paused()},
            {"station",QJsonObject::fromVariantMap(station)},{"title",b.title()},{"volume",b.volume()},{"playbackStatus",b.playbackStatus()}});
    }
    if ((cmd == "favorites" || cmd == "list" || cmd == "export") && args.size() == 1) return success(stations(b,b.savedFavorites()));
    if (cmd == "recent" && args.size() == 1) return success(stations(b,b.savedRecent()));
    if (cmd == "import" && args.size() == 2) {
        QJsonParseError error;
        auto doc = QJsonDocument::fromJson(args[1].toUtf8(), &error);
        if (error.error != QJsonParseError::NoError || !doc.isArray()) return commandError(2,"Expected a JSON station array");
        return b.importFavorites(doc.array().toVariantList()) ? success() : commandError(2,"Invalid favorites file");
    }
    if (cmd == "add" && args.size() == 3)
        return b.addStation(args[1],args[2]) ? success() : commandError(2,"Invalid or duplicate station");
    if (cmd == "favorite" && args.size() == 3 && (args[2] == "on" || args[2] == "off"))
        return b.setFavorite(args[1], args[2] == "on") ? success() : commandError(3,"Station not found");
    if (cmd == "volume" && args.size() == 2) {
        bool ok = false; const double v = args[1].toDouble(&ok);
        if (!ok || !std::isfinite(v) || v < 0 || v > 1) return commandError(2,"Volume must be between 0 and 1");
        b.setVolume(v); return success(QJsonObject{{"volume",b.volume()}});
    }
    if (cmd == "play" && args.size() == 2)
        return b.playStation(args[1]) ? success(QJsonObject{{"accepted",true}}) : commandError(3,"Station not found");
    if (args.size() == 1) {
        if (cmd == "pause") b.pause();
        else if (cmd == "stop") b.stop();
        else if (cmd == "next" && b.canNext()) b.next();
        else if (cmd == "previous" && b.canPrevious()) b.previous();
        else if (cmd == "resume" && b.canPlay()) b.resume();
        else return commandError(2,"Unknown or unavailable command");
        return success();
    }
    return commandError(2,"Invalid command arguments");
}
CommandServer::CommandServer(Backend &backend, QObject *parent) : QLocalServer(parent) {
    setSocketOptions(QLocalServer::UserAccessOption);
    connect(this,&QLocalServer::newConnection,this,[this,&backend] {
        while (auto *socket = nextPendingConnection()) {
            socket->setReadBufferSize(65537);
            connect(socket,&QLocalSocket::disconnected,socket,&QObject::deleteLater);
            auto *timer = new QTimer(socket);
            timer->setSingleShot(true); timer->start(5000);
            connect(timer,&QTimer::timeout,socket,&QLocalSocket::abort);
            connect(socket,&QLocalSocket::readyRead,this,[socket,&backend] {
                if (socket->bytesAvailable() > 65536) { socket->abort(); return; }
                if (!socket->canReadLine()) return;
                const auto value = QJsonDocument::fromJson(socket->readLine()).array();
                QStringList args;
                bool valid = !value.isEmpty();
                for (const auto &arg : value) { valid &= arg.isString(); args.append(arg.toString()); }
                auto result = valid ? executeCommand(backend,args) : commandError(2,"Invalid request");
                if (!backend.storageError().isEmpty()) result = commandError(5,backend.storageError());
                socket->write(QJsonDocument(result).toJson(QJsonDocument::Compact) + '\n');
                socket->disconnectFromServer();
            });
        }
    });
}
bool CommandServer::start() {
    // Caller holds the profile owner's lock, so a stale endpoint is safe to remove.
    QLocalServer::removeServer(ownerEndpoint());
    return listen(ownerEndpoint());
}
QJsonObject requestOwner(const QStringList &args, bool &connected) {
    QLocalSocket socket;
    socket.connectToServer(ownerEndpoint());
    connected = socket.waitForConnected(500);
    if (!connected) return commandError(4,"No running player");
    const auto bytes = QJsonDocument(QJsonArray::fromStringList(args)).toJson(QJsonDocument::Compact) + '\n';
    if (bytes.size() > 65536) return commandError(2,"Request too large");
    socket.write(bytes);
    if (socket.bytesToWrite() && !socket.waitForBytesWritten(2000)) return commandError(6,"Request outcome unknown");
    QByteArray reply;
    while (!reply.contains('\n')) {
        reply += socket.readAll();
        if (reply.size() > 8*1024*1024) return commandError(6,"Response too large");
        if (reply.contains('\n')) break;
        if (!socket.waitForReadyRead(5000)) return commandError(6,"Request outcome unknown");
    }
    const auto result = QJsonDocument::fromJson(reply).object();
    return result.contains("exitCode") ? result : commandError(6,"Invalid response");
}
