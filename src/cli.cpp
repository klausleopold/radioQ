#include "cli.h"
#include "backend.h"
#include <QEventLoop>
#include <QJsonDocument>
#include <QTextStream>
#include <QTimer>
#include <QUrl>

int runCli(const QStringList &args) {
    QTextStream out(stdout), err(stderr);
    const QString cmd = args.value(1);
    if (cmd == "--help" || cmd == "help") {
        out << "radioq [open | search [name] [--country ES] | favorites | recent | play <stream-url> | --version]\n"
               "Lists are JSON; play streams audio in the foreground until Ctrl+C.\n";
        return 0;
    }
    if (cmd == "--version") { out << "radioQ 0.1.0\n"; return 0; }
    Backend backend;
    if (cmd == "favorites" || cmd == "recent") {
        backend.browse(cmd == "favorites" ? 0 : 2, {}, {});
    } else if (cmd == "search") {
        QString query, country;
        for (int i = 2; i < args.size(); ++i) {
            if (args[i] == "--country" && i + 1 < args.size()) country = args[++i].toUpper();
            else if (!args[i].startsWith('-') && query.isEmpty()) query = args[i];
            else { err << "Invalid search argument\n"; return 2; }
        }
        QEventLoop loop;
        QTimer timeout;
        timeout.setSingleShot(true);
        QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
        backend.browse(1, query, country);
        QObject::connect(&backend, &Backend::changed, &loop, &QEventLoop::quit);
        timeout.start(20000);
        loop.exec();
        if (!backend.status().isEmpty()) { err << backend.status() << '\n'; return 1; }
    } else if (cmd == "play" && args.size() == 3) {
        const QUrl url(args[2]);
        if (!url.isValid() || url.host().isEmpty() || !QStringList{"http","https"}.contains(url.scheme())) {
            err << "Expected an HTTP(S) stream URL\n"; return 2;
        }
        QMediaPlayer player;
        QAudioOutput audio;
        audio.setVolume(backend.volume());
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
    out << QJsonDocument::fromVariant(backend.stations()).toJson(QJsonDocument::Indented);
    return 0;
}
