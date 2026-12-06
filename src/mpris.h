#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusObjectPath>
#include <QVariantMap>
#include <QtNumeric>
#include "backend.h"

// The MPRIS bridge belongs to the GUI, not the independent CLI player.
class Mpris : public QObject {
    Q_OBJECT
public:
    explicit Mpris(Backend &backend, QObject *parent = nullptr);
    ~Mpris() override;
    QString serviceName() const { return service; }
signals:
    void raiseRequested();
    void quitRequested();
private:
    QString service;
    QDBusConnection bus;
};

class MprisRoot : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit READ canQuit)
    Q_PROPERTY(bool CanRaise READ canRaise)
    Q_PROPERTY(bool HasTrackList READ hasTrackList)
    Q_PROPERTY(QString Identity READ identity)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry)
    Q_PROPERTY(QStringList SupportedUriSchemes READ supportedUriSchemes)
    Q_PROPERTY(QStringList SupportedMimeTypes READ supportedMimeTypes)
public:
    explicit MprisRoot(Mpris *parent) : QDBusAbstractAdaptor(parent), owner(parent) {}
    bool canQuit() const { return true; }
    bool canRaise() const { return true; }
    bool hasTrackList() const { return false; }
    QString identity() const { return QStringLiteral("radioQ"); }
    QString desktopEntry() const { return QStringLiteral("radioq"); }
    QStringList supportedUriSchemes() const { return {}; }
    QStringList supportedMimeTypes() const { return {}; }
public slots:
    void Raise() { emit owner->raiseRequested(); }
    void Quit() { emit owner->quitRequested(); }
private:
    Mpris *owner;
};

class MprisPlayer : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus READ playbackStatus)
    Q_PROPERTY(double Rate READ rate WRITE setRate)
    Q_PROPERTY(QVariantMap Metadata READ metadata)
    Q_PROPERTY(double Volume READ volume WRITE setVolume)
    Q_PROPERTY(qlonglong Position READ position)
    Q_PROPERTY(double MinimumRate READ rate)
    Q_PROPERTY(double MaximumRate READ rate)
    Q_PROPERTY(bool CanGoNext READ canGoNext)
    Q_PROPERTY(bool CanGoPrevious READ canGoPrevious)
    Q_PROPERTY(bool CanPlay READ canPlay)
    Q_PROPERTY(bool CanPause READ canPause)
    Q_PROPERTY(bool CanSeek READ canSeek)
    Q_PROPERTY(bool CanControl READ canControl)
public:
    MprisPlayer(Mpris *parent, Backend &backend);
    QString playbackStatus() const;
    QVariantMap metadata() const;
    double volume() const { return backend.volume(); }
    void setVolume(double value) { if (qIsFinite(value)) backend.setVolume(value); }
    double rate() const { return 1.0; }
    void setRate(double) {}  // Live streams run at their original speed.
    qlonglong position() const { return 0; }
    bool canGoNext() const { return backend.canNext(); }
    bool canGoPrevious() const { return backend.canPrevious(); }
    bool canPlay() const { return backend.canPlay(); }
    bool canPause() const { return backend.canPlay(); }
    bool canSeek() const { return false; }
    bool canControl() const { return true; }
public slots:
    void Next() { backend.next(); }
    void Previous() { backend.previous(); }
    void Pause() { backend.pause(); }
    void PlayPause() { if (backend.playing()) Pause(); else Play(); }
    void Stop() { backend.stop(); }
    void Play() { backend.resume(); }
    void Seek(qlonglong) {}
    void SetPosition(const QDBusObjectPath &, qlonglong) {}
    void OpenUri(const QString &) {}
signals:
    void Seeked(qlonglong position);
private:
    void publishChanges();
    Backend &backend;
    QVariantMap previous;
};
