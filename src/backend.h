#pragma once
#include <QObject>
#include <QVariantList>
#include <QNetworkAccessManager>
#include <QSettings>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <memory>
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList stations READ stations NOTIFY changed)
    Q_PROPERTY(QVariantMap current READ current NOTIFY changed)
    Q_PROPERTY(bool playing READ playing NOTIFY changed)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY changed)
    Q_PROPERTY(bool favorite READ favorite NOTIFY changed)
public:
    explicit Backend(QObject *parent = nullptr, bool persistent = true);
    QVariantList stations() const { return shown; }
    QVariantMap current() const { return active; }
    bool playing() const;
    QString title() const;
    QString status() const { return message; }
    double volume() const { return level; }
    bool favorite() const;
    void setVolume(double value);
    Q_INVOKABLE void browse(int mode, const QString &query, const QString &country);
    Q_INVOKABLE void play(int index);
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void toggleFavorite();
    Q_INVOKABLE void addStation(const QString &name, const QString &url);
signals:
    void changed();
private:
    void save();
    void start(const QVariantMap &station);
    QVariantList favorites, recent, shown;
    QVariantMap active;
    QNetworkAccessManager network;
    std::unique_ptr<QSettings> settings;
    std::unique_ptr<QAudioOutput> output;
    std::unique_ptr<QMediaPlayer> player;
    QString message, filter, nation;
    int tab = 0, generation = 0;
    double level = .7;
};
