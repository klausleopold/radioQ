#pragma once

#include <QObject>
#include <QNetworkAccessManager>
#include <QTimer>
#include <QUrl>

// A bounded, read-only metadata request for the currently playing stream.
// Audio playback belongs to QMediaPlayer and never waits for these requests.
class NowPlaying : public QObject {
    Q_OBJECT
public:
    explicit NowPlaying(QNetworkAccessManager *network, QObject *parent = nullptr, int refreshMs = 30000);
    ~NowPlaying() override;
    void start(const QUrl &url);
    void stop();
    QString title() const { return currentTitle; }
    bool authoritative() const { return authoritativeSource; }
signals:
    void changed();
private:
    enum class Source { Icy, Icecast, AzuraCast, Shoutcast };
    void probe();
    void request(const QUrl &url, Source source);
    void consume();
    void finishProbe();
    void complete(const QString &title);
    void cancelReply();
    void setTitle(const QString &title);
    void setAuthoritative();
    QString apiTitle() const;

    QNetworkAccessManager *network;
    QNetworkReply *reply = nullptr;
    QTimer refresh, deadline;
    QUrl stream, resolvedStream;
    Source source = Source::Icy;
    QByteArray body;
    qint64 interval = 0, skipped = 0;
    int blocks = 0, metadataSize = -1;
    QString currentTitle;
    bool authoritativeSource = false;
    const int refreshMs;
};
