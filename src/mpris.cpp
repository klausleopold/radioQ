#include "mpris.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDBusMessage>
#include <QUrl>

namespace {
const QString path = QStringLiteral("/org/mpris/MediaPlayer2");
const QString playerInterface = QStringLiteral("org.mpris.MediaPlayer2.Player");
}

Mpris::Mpris(Backend &backend, QObject *parent)
    : QObject(parent), bus(QDBusConnection::sessionBus()) {
    if (!bus.isConnected()) return;
    new MprisRoot(this);
    new MprisPlayer(this, backend);
    if (!bus.registerObject(path, this, QDBusConnection::ExportAdaptors)) return;
    const QString base = QStringLiteral("org.mpris.MediaPlayer2.radioq");
    const QString instance = base + QStringLiteral(".instance") + QString::number(QCoreApplication::applicationPid());
    if (bus.registerService(base)) service = base;
    else if (bus.registerService(instance)) service = instance;
    else bus.unregisterObject(path);
}

Mpris::~Mpris() {
    if (service.isEmpty()) return;
    bus.unregisterService(service);
    bus.unregisterObject(path);
}

MprisPlayer::MprisPlayer(Mpris *parent, Backend &backend)
    : QDBusAbstractAdaptor(parent), backend(backend) {
    connect(&backend, &Backend::changed, this, &MprisPlayer::publishChanges);
    publishChanges();
}

QString MprisPlayer::playbackStatus() const {
    if (backend.playing()) return QStringLiteral("Playing");
    return backend.paused() ? QStringLiteral("Paused") : QStringLiteral("Stopped");
}

QVariantMap MprisPlayer::metadata() const {
    const auto station = backend.current();
    if (station.isEmpty())
        return {{QStringLiteral("mpris:trackid"), QVariant::fromValue(QDBusObjectPath(QStringLiteral("/org/mpris/MediaPlayer2/TrackList/NoTrack")))}};
    const auto name = station.value("name").toString();
    const auto title = backend.title();
    const auto id = QCryptographicHash::hash(station.value("url_resolved").toString().toUtf8(),
                                             QCryptographicHash::Sha256).toHex();
    QVariantMap result{
        {"mpris:trackid", QVariant::fromValue(QDBusObjectPath(QStringLiteral("/org/radioq/Station/") + QString::fromLatin1(id)))},
        {"xesam:title", title.isEmpty() ? name : title},
        {"xesam:artist", QStringList{name}}
    };
    const QUrl art(backend.cover(station));
    if (art.isValid() && QStringList{"http", "https", "file"}.contains(art.scheme()))
        result.insert("mpris:artUrl", art.toString(QUrl::FullyEncoded));
    return result;
}

void MprisPlayer::publishChanges() {
    QVariantMap current{
        {"PlaybackStatus", playbackStatus()}, {"Metadata", metadata()}, {"Volume", volume()},
        {"CanGoNext", canGoNext()}, {"CanGoPrevious", canGoPrevious()},
        {"CanPlay", canPlay()}, {"CanPause", canPause()}
    };
    QVariantMap changed;
    for (auto it = current.cbegin(); it != current.cend(); ++it)
        if (!previous.contains(it.key()) || previous.value(it.key()) != it.value())
            changed.insert(it.key(), it.value());
    previous = current;
    if (changed.isEmpty() || static_cast<Mpris *>(parent())->serviceName().isEmpty()) return;
    auto signal = QDBusMessage::createSignal(path, QStringLiteral("org.freedesktop.DBus.Properties"),
                                            QStringLiteral("PropertiesChanged"));
    signal << playerInterface << changed << QStringList{};
    QDBusConnection::sessionBus().send(signal);
}
