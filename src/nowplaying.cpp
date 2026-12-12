#include "nowplaying.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QStringDecoder>
#include <QUrlQuery>

namespace {
constexpr qint64 maxInterval = 128 * 1024;
constexpr qint64 maxJson = 256 * 1024;
constexpr int maxBlocks = 3;

bool webUrl(const QUrl &url) {
    return url.isValid() && !url.host().isEmpty() &&
           (url.scheme() == "http" || url.scheme() == "https");
}

QString clean(QString text) {
    // Bound remote strings and keep control characters out of UI/CLI metadata.
    text.remove(QRegularExpression("[\\x{0000}-\\x{0008}\\x{000b}\\x{000c}\\x{000e}-\\x{001f}\\x{007f}]"));
    return text.simplified().left(512);
}

QString combine(const QString &artist, const QString &title) {
    const auto name = clean(title), performer = clean(artist);
    if (name.isEmpty()) return {};
    if (performer.isEmpty() || name.startsWith(performer + " - ", Qt::CaseInsensitive))
        return name;
    return clean(performer + " - " + name);
}

QString icyTitle(const QByteArray &metadata) {
    // ICY uses a length byte in units of 16 bytes, padded with NULs.
    // Servers can send UTF-8 or legacy Latin-1.
    auto bytes = metadata;
    while (bytes.endsWith('\0')) bytes.chop(1);
    QStringDecoder utf8(QStringDecoder::Utf8);
    QString text = utf8(bytes);
    if (utf8.hasError()) text = QString::fromLatin1(bytes);
    static const QRegularExpression field("(?:^|;)StreamTitle='(.*?)';",
                                           QRegularExpression::DotMatchesEverythingOption);
    return clean(field.match(text).captured(1));
}

bool sameStream(const QString &candidate, const QUrl &stream) {
    const QUrl url(candidate);
    return webUrl(url) && url.adjusted(QUrl::RemoveFragment) == stream.adjusted(QUrl::RemoveFragment);
}
}

NowPlaying::NowPlaying(QNetworkAccessManager *manager, QObject *parent, int refreshMs)
    : QObject(parent), network(manager), refreshMs(refreshMs) {
    refresh.setSingleShot(true);
    deadline.setSingleShot(true);
    connect(&refresh, &QTimer::timeout, this, &NowPlaying::probe);
    connect(&deadline, &QTimer::timeout, this, [this] {
        if (source == Source::Icy) finishProbe();
        else complete({});
    });
}

NowPlaying::~NowPlaying() {
    cancelReply();
}

void NowPlaying::start(const QUrl &url) {
    if (stream == url) return;
    stop();
    if (!webUrl(url)) return;
    stream = url;
    probe();
}

void NowPlaying::stop() {
    refresh.stop();
    cancelReply();
    stream = QUrl();
    resolvedStream = QUrl();
    authoritativeSource = false;
    setTitle({});
}

void NowPlaying::setTitle(const QString &title) {
    if (currentTitle == title) return;
    currentTitle = title;
    emit changed();
}

void NowPlaying::setAuthoritative() {
    if (authoritativeSource) return;
    authoritativeSource = true;
    emit changed();
}

void NowPlaying::cancelReply() {
    deadline.stop();
    if (!reply) return;
    auto *old = reply;
    reply = nullptr;
    old->disconnect(this);
    old->abort();
    old->deleteLater();
}

void NowPlaying::probe() {
    if (stream.isEmpty()) return;
    resolvedStream = stream;
    interval = skipped = blocks = 0;
    metadataSize = -1;
    request(stream, Source::Icy);
}

void NowPlaying::request(const QUrl &url, Source type) {
    cancelReply();
    source = type;
    body.clear();
    QNetworkRequest req(url);
    req.setRawHeader("User-Agent", "radioQ");
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    req.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    req.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, type == Source::Icy
        ? QNetworkRequest::NoLessSafeRedirectPolicy : QNetworkRequest::SameOriginRedirectPolicy);
    req.setMaximumRedirectsAllowed(5);
    if (type == Source::Icy) req.setRawHeader("Icy-MetaData", "1");
    else {
        setAuthoritative();
        req.setRawHeader("Accept", "application/json");
    }
    reply = network->get(req);
    reply->setReadBufferSize(64 * 1024);
    auto *pending = reply;
    connect(reply, &QNetworkReply::metaDataChanged, this, &NowPlaying::consume);
    connect(reply, &QNetworkReply::readyRead, this, &NowPlaying::consume);
    connect(reply, &QNetworkReply::finished, this, [this, pending] {
        consume();
        if (reply != pending) return;
        if (source == Source::Icy) finishProbe();
        else complete(reply->error() == QNetworkReply::NoError ? apiTitle() : QString());
    });
    // Absolute deadline, including servers that trickle data indefinitely.
    deadline.start(type == Source::Icy ? 8000 : 5000);
}

void NowPlaying::consume() {
    if (!reply) return;
    const auto status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status != 200 && status != 206) return;
    if (source != Source::Icy) {
        if (reply->bytesAvailable() > maxJson - body.size()) { complete({}); return; }
        body += reply->readAll();
        return;
    }
    if (!interval) {
        bool ok = false;
        interval = reply->rawHeader("icy-metaint").toLongLong(&ok);
        if (!ok || interval <= 0 || interval > maxInterval) { finishProbe(); return; }
        setAuthoritative();
    }
    // Consume only a few metadata intervals, discarding audio immediately.
    // A zero-length block means no new metadata, not an empty StreamTitle.
    while (reply && reply->bytesAvailable() > 0) {
        if (skipped < interval) {
            const auto bytes = reply->read(qMin(interval - skipped, qint64(16384)));
            if (bytes.isEmpty()) return;
            skipped += bytes.size();
            continue;
        }
        if (metadataSize < 0) {
            char size;
            if (!reply->getChar(&size)) return;
            metadataSize = static_cast<unsigned char>(size) * 16;
        }
        if (metadataSize > body.size()) {
            const auto bytes = reply->read(metadataSize - body.size());
            if (bytes.isEmpty()) return;
            body += bytes;
            if (body.size() < metadataSize) return;
        }
        if (metadataSize) {
            const auto title = icyTitle(body);
            if (!title.isEmpty()) { complete(title); return; }
            // An explicit empty title can be supplemented by a public API.
            finishProbe();
            return;
        }
        if (++blocks >= maxBlocks) { finishProbe(); return; }
        skipped = 0;
        metadataSize = -1;
        body.clear();
    }
}

void NowPlaying::finishProbe() {
    // Only recognized streaming platforms, using documented public endpoints
    // on the actual stream origin; never guess endpoints on station websites.
    if (!reply) { complete({}); return; }
    const auto status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray server = reply->rawHeader("Server").toLower();
    resolvedStream = reply->url();
    cancelReply();
    if (status != 200 || !webUrl(resolvedStream)) { complete({}); return; }
    QUrl api = resolvedStream;
    api.setUserInfo({});
    api.setQuery(QString());
    api.setFragment(QString());

    // AzuraCast's normal web-proxied listen URL includes the station shortcode.
    static const QRegularExpression azura("^/listen/([A-Za-z0-9_-]+)/[^/]+$");
    const auto match = azura.match(resolvedStream.path());
    if (match.hasMatch()) {
        api.setPath("/api/nowplaying/" + match.captured(1));
        request(api, Source::AzuraCast);
    } else if (server.startsWith("icecast")) {
        api.setPath("/status-json.xsl");
        request(api, Source::Icecast);
    } else if (server.startsWith("shoutcast")) {
        // DNAS public statistics are per stream ID. Only use an unambiguous
        // numbered stream URL or the documented default root stream.
        static const QRegularExpression numbered("^/stream/([1-9][0-9]*)/?$");
        const auto id = numbered.match(resolvedStream.path());
        QString sid = id.captured(1);
        if (resolvedStream.path().isEmpty() || resolvedStream.path() == "/")
            sid = QUrlQuery(resolvedStream).queryItemValue("sid");
        if (sid.isEmpty() && (resolvedStream.path().isEmpty() || resolvedStream.path() == "/"))
            sid = "1";
        if (!QRegularExpression("^[1-9][0-9]{0,8}$").match(sid).hasMatch()) { complete({}); return; }
        api.setPath("/stats");
        QUrlQuery query;
        query.addQueryItem("sid", sid);
        query.addQueryItem("json", "1");
        api.setQuery(query);
        request(api, Source::Shoutcast);
    } else {
        complete({});
    }
}

QString NowPlaying::apiTitle() const {
    const auto root = QJsonDocument::fromJson(body).object();
    if (source == Source::Icecast) {
        const auto value = root.value("icestats").toObject().value("source");
        const auto entries = value.isArray() ? value.toArray() : QJsonArray{value};
        for (const auto &entry : entries) {
            const auto mount = entry.toObject();
            if (sameStream(mount.value("listenurl").toString(), resolvedStream))
                return combine(mount.value("artist").toString(), mount.value("title").toString());
        }
    } else if (source == Source::AzuraCast) {
        const auto station = root.value("station").toObject();
        bool matches = sameStream(station.value("listen_url").toString(), resolvedStream);
        for (const auto &mount : station.value("mounts").toArray())
            matches |= sameStream(mount.toObject().value("url").toString(), resolvedStream);
        if (!matches || !root.value("is_online").toBool()) return {};
        const auto song = root.value("now_playing").toObject().value("song").toObject();
        const auto title = combine(song.value("artist").toString(), song.value("title").toString());
        return title.isEmpty() ? clean(song.value("text").toString()) : title;
    } else if (source == Source::Shoutcast && root.value("streamstatus").toInt() == 1) {
        return clean(root.value("songtitle").toString());
    }
    return {};
}

void NowPlaying::complete(const QString &title) {
    cancelReply();
    setTitle(title);
    // Back off for unsupported stations or failures; never overlap requests.
    if (!stream.isEmpty()) refresh.start(title.isEmpty() ? 4 * refreshMs : refreshMs);
}
