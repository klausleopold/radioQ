#include "cli.h"
#include "backend.h"
#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonArray>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include <QLockFile>
#include <QFile>
#include <QCoreApplication>
#include "commands.h"
#include "profile.h"

int runCli(const QStringList &input) {
    QStringList args = input.mid(1);
    const bool json = args.removeAll("--json") > 0;
    QTextStream out(stdout), err(stderr);
    const QString cmd = args.value(0);
    auto report = [&](const QJsonObject &result) {
        int code = result.value("exitCode").toInt(6);
        if (json) (code ? err : out) << QJsonDocument(result).toJson(QJsonDocument::Indented);
        else if (code) err << result.value("error").toObject().value("message").toString() << Qt::endl;
        else if (result.value("data").isArray()) out << QJsonDocument(result.value("data").toArray()).toJson(QJsonDocument::Indented);
        else out << QJsonDocument(result.value("data").toObject()).toJson(QJsonDocument::Indented);
        return code;
    };
    if (cmd == "--help" || cmd == "help") {
        out << "radioq [--profile ABSOLUTE_PATH] [--json] COMMAND\n"
               "open | status | list | favorites | recent | export | import FILE | search [name] [--country ES]\n"
               "add NAME URL | favorite ID on|off | volume 0..1 | play ID|URL | pause | stop | resume | next | previous\n"
               "play --foreground URL: independent player until Ctrl+C. --version / --help.\n";
        return 0;
    }
    if (cmd == "--version") { out << "radioQ 1.2.1\n"; return 0; }
    if (cmd == "import") {
        if (args.size() != 2) return report(commandError(2,"Usage: import FILE"));
        QFile file(args[1]);
        if (!file.open(QIODevice::ReadOnly) || file.size() > 48000)
            return report(commandError(2,"Cannot read favorites file or file exceeds 48 KB"));
        QJsonParseError error;
        auto doc = QJsonDocument::fromJson(file.readAll(), &error);
        if (doc.isObject() && doc.object().value("data").isArray()) doc = QJsonDocument(doc.object().value("data").toArray());
        if (error.error != QJsonParseError::NoError || !doc.isArray())
            return report(commandError(2,"Expected a JSON station array"));
        args[1] = QString::fromUtf8(doc.toJson(QJsonDocument::Compact));
    }
    const bool foreground = cmd == "play" && args.size() == 3 && args[1] == "--foreground";
    if (!foreground && cmd != "search") {
        bool connected = false;
        const auto response = requestOwner(args, connected);
        if (connected) return report(response);
        QLockFile lock(ownerLockPath());
        if (!lock.tryLock(0)) return report(commandError(4,"Player busy or not responding"));
        if (cmd == "play" && args.size() == 2 && QUrl(args[1]).scheme().startsWith("http")) {
            // Legacy independent URL playback when no GUI owner exists.
        } else if (QStringList{"play","pause","stop","resume","next","previous"}.contains(cmd)) {
            return report(commandError(4,"Open radioQ before controlling playback"));
        } else {
            Backend backend;
            const auto response = executeCommand(backend,args);
            return report(backend.storageError().isEmpty() ? response : commandError(5,backend.storageError()));
        }
    }
    // An independent search or foreground player never writes persistent data.
    Backend backend(nullptr, false);
    if (cmd == "search") {
        QString query, country;
        for (int i = 1; i < args.size(); ++i) {
            if (args[i] == "--country" && i + 1 < args.size()) country = args[++i].toUpper();
            else if (!args[i].startsWith('-') && query.isEmpty()) query = args[i];
            else { return report(commandError(2,"Invalid search argument")); }
        }
        QEventLoop loop;
        QTimer timeout;
        timeout.setSingleShot(true);
        QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
        backend.browse(1, query, country);
        QObject::connect(&backend, &Backend::changed, &loop, &QEventLoop::quit);
        timeout.start(20000);
        loop.exec();
        if (!timeout.isActive()) { backend.cancelSearch(); return report(commandError(5,"Directory search timed out")); }
        if (!backend.status().isEmpty()) return report(commandError(5,backend.status()));
    } else if (cmd == "play" && (args.size() == 2 || foreground)) {
        const QUrl url(args.last());
        if (!url.isValid() || url.host().isEmpty() || !QStringList{"http","https"}.contains(url.scheme())) {
            return report(commandError(2,"Expected an HTTP(S) stream URL"));
        }
        QMediaPlayer player;
        QAudioOutput audio;
        audio.setVolume(QSettings("radioQ","radioQ").value("volume",.7).toDouble());
        player.setAudioOutput(&audio);
        QEventLoop loop;
        int result = 0;
        QObject::connect(&player, &QMediaPlayer::errorOccurred, &loop, [&](QMediaPlayer::Error, const QString &message) {
            err << message << '\n'; result = 1; loop.quit();
        });
        QObject::connect(&player, &QMediaPlayer::mediaStatusChanged, &loop, [&](QMediaPlayer::MediaStatus status) {
            if (status == QMediaPlayer::EndOfMedia) loop.quit();
        });
        player.setSource(url);
        player.play();
        loop.exec();
        return result;
    } else { err << "Unknown command; see radioq --help\n"; return 2; }
    QJsonArray data;
    for (const auto &item : backend.stations()) {
        auto station = item.toMap();
        station["id"] = backend.stationId(station);
        data.append(QJsonObject::fromVariantMap(station));
    }
    return report(QJsonObject{{"version",1},{"ok",true},{"exitCode",0},{"data",data}});
}
