#pragma once
#include <QObject>
#include <QSet>
#include <QNetworkReply>
#include <QVariantList>
#include <QNetworkAccessManager>
#include <QSettings>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <memory>
#include "nowplaying.h"
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList regions READ regions NOTIFY regionsChanged)
    Q_PROPERTY(bool regionsLoading READ regionsLoading NOTIFY regionsChanged)
    Q_PROPERTY(QVariantList countries READ countries NOTIFY countriesChanged)
    Q_PROPERTY(QVariantList stations READ stations NOTIFY stationsChanged)
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(QString storageError READ storageError NOTIFY changed)
    Q_PROPERTY(QVariantMap current READ current NOTIFY changed)
    Q_PROPERTY(bool playing READ playing NOTIFY changed)
    Q_PROPERTY(bool paused READ paused NOTIFY changed)
    Q_PROPERTY(bool canNext READ canNext NOTIFY changed)
    Q_PROPERTY(bool canPrevious READ canPrevious NOTIFY changed)
    Q_PROPERTY(QString coverStatus READ coverStatus NOTIFY coversChanged)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString playbackStatus READ playbackStatus NOTIFY changed)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY changed)
    Q_PROPERTY(bool favorite READ favorite NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
public:
    explicit Backend(QObject *parent = nullptr, bool persistent = true, QNetworkAccessManager *manager = nullptr);
    QVariantList stations() const { return shown; }
    int revision() const { return changeRevision; }
    QString storageError() const { return persistenceError; }
    QVariantList savedFavorites() const { return favorites; }
    QVariantList savedRecent() const { return recent; }
    Q_INVOKABLE QString stationId(const QVariantMap &station) const;
    bool playStation(const QString &idOrUrl);
    bool setFavorite(const QString &id, bool value);
    bool importFavorites(const QVariantList &entries);
    Q_INVOKABLE bool editStation(const QVariantMap &entry, const QString &name, const QString &url, const QString &website);
    QVariantMap current() const { return active; }
    bool playing() const;
    QString title() const;
    QString status() const { return message; }
    QString playbackStatus() const;
    double volume() const { return level; }
    bool favorite() const;
    void setVolume(double value);
    bool paused() const { return livePaused; }
    bool canPlay() const { return !active.isEmpty() || !shown.isEmpty(); }
    bool canNext() const { return playbackIndex >= 0 && playbackIndex + 1 < playbackQueue.size(); }
    bool canPrevious() const { return playbackIndex > 0; }
    void resume();
    Q_INVOKABLE void pause();
    void stop();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    QVariantList countries() const;
    Q_INVOKABLE void refreshCountries() { emit countriesChanged(); }
    Q_INVOKABLE void browse(int mode, const QString &query, const QString &country, const QString &region = {}, const QString &genre = {},
                            const QString &browseView = {});
    Q_INVOKABLE void loadRegions(const QString &country);
    QVariantList regions() const { return regionList; }
    bool regionsLoading() const { return loadingRegions; }
    Q_INVOKABLE void play(int index);
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void toggleFavorite();
    Q_INVOKABLE bool isFavorite(const QVariantMap &station) const;
    Q_INVOKABLE void toggleStationFavorite(const QVariantMap &station);
    Q_INVOKABLE bool addStation(const QString &name, const QString &url);
    Q_INVOKABLE void moveFavorite(int from, int to);
    Q_INVOKABLE bool setCover(const QVariantMap &station, const QString &url);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void cancelSearch();
    Q_INVOKABLE void copyStreamUrl(const QVariantMap &station);
    bool canUndo() const { return !undoStack.isEmpty(); }
    bool canRedo() const { return !redoStack.isEmpty(); }
    Q_INVOKABLE bool isWebUrl(const QString &url) const;
    Q_INVOKABLE void findCovers(const QVariantMap &station, const QString &keywords = {});
    Q_INVOKABLE QString cover(const QVariantMap &station) const;
    Q_PROPERTY(QVariantList covers READ covers NOTIFY coversChanged)
    QVariantList covers() const { return candidates; }
    QString coverStatus() const { return coverMessage; }
    Q_INVOKABLE void cancelCovers();
    Q_INVOKABLE void toggleMute();
signals:
    void regionsChanged();
    void countriesChanged();
    void coversChanged();
    void changed();
    void stationsAboutToChange();
    void stationsChanged();
private:
    struct EditState { QVariantList favorites; QVariantMap covers; };
    QList<EditState> undoStack, redoStack;
    void rememberEdit();
    void restoreEdit(const EditState &state);
    bool save();
    void replaceShown(const QVariantList &entries);
    void start(const QVariantMap &station);
    QVariantList favorites, recent, shown, playbackQueue;
    int playbackIndex = -1;
    bool livePaused = false;
    QVariantMap active, overrides;
    QVariantList candidates, regionList;
    int regionGeneration = 0;
    bool loadingRegions = false;
    int coverGeneration = 0;
    QSet<QNetworkReply *> coverReplies;
    QString coverMessage;
    bool coverFailed = false;
    void finishCoverReply(QNetworkReply *reply);
    double unmutedLevel = .7;
    QNetworkAccessManager *network;
    NowPlaying nowPlaying;
    QSet<QNetworkReply *> searchReplies;
    std::unique_ptr<QSettings> settings;
    std::unique_ptr<QAudioOutput> output;
    std::unique_ptr<QMediaPlayer> player;
    QString message, playbackError, persistenceError, filter, nation;
    int changeRevision = 0;
    int tab = 0, generation = 0;
    double level = .7;
};
