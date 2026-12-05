#include "backend.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkReply>
#include <QUrlQuery>
#include <QRegularExpression>
#include <QMediaMetaData>
#include <algorithm>

Backend::Backend(QObject *parent, bool persistent) : QObject(parent) {
    if (persistent) {
        settings = std::make_unique<QSettings>("radioQ", "radioQ");
        QSettings legacy("omRadio", "omRadio");
        for (const auto &key : {"favorites", "recent", "volume"})
            if (!settings->contains(key) && legacy.contains(key)) settings->setValue(key, legacy.value(key));
        overrides = settings->value("covers").toMap();
        favorites = settings->value("favorites").toList();
        recent = settings->value("recent").toList();
        level = settings->value("volume", .7).toDouble();
    }
    browse(0, {}, {});
}
bool Backend::playing() const { return player && player->playbackState() == QMediaPlayer::PlayingState; }
QString Backend::title() const { return player ? player->metaData().stringValue(QMediaMetaData::Title) : QString(); }
bool Backend::favorite() const { return !active.isEmpty() && isFavorite(active); }
void Backend::save() {
    if (settings) { settings->setValue("covers", overrides); settings->setValue("favorites", favorites); settings->setValue("recent", recent); settings->setValue("volume",level); }
}
void Backend::setVolume(double value) { level = std::clamp(value,0.,1.); if(output) output->setVolume(level); save(); emit changed(); }
void Backend::browse(int mode, const QString &query, const QString &country) {
    tab=mode; filter=query; nation=country; const int request=++generation;
    shown.clear(); message.clear();
    if(mode!=1) {
        for(const auto &v : mode==0 ? favorites : recent) {
            auto s=v.toMap();
            if(s.value("name").toString().contains(query,Qt::CaseInsensitive) &&
               (country.isEmpty() || s.value("countrycode").toString()==country)) shown << v;
        }
        emit changed(); return;
    }
    QUrl url("https://de1.api.radio-browser.info/json/stations/search");
    QUrlQuery q; if (!query.isEmpty()) q.addQueryItem("name",query); if (!country.isEmpty()) q.addQueryItem("countrycode",country);
    q.addQueryItem("hidebroken","true"); q.addQueryItem("order","votes"); q.addQueryItem("reverse","true"); q.addQueryItem("limit","100"); url.setQuery(q);
    QNetworkRequest req(url); req.setRawHeader("User-Agent","radioQ/0.1"); req.setTransferTimeout(15000);
    message=tr("Searching…"); emit changed();
    auto *reply=network.get(req);
    connect(reply,&QNetworkReply::finished,this,[this,reply,request]{
        if(request==generation) {
            message.clear();
            if(reply->error()!=QNetworkReply::NoError) message=tr("Station directory unavailable");
            else for(const auto &entry: QJsonDocument::fromJson(reply->readAll()).array()) {
                auto s=entry.toObject().toVariantMap();
                if(!s.value("url_resolved").toString().isEmpty()) shown<<s;
            }
            emit changed();
        }
        reply->deleteLater();
    });
}
void Backend::start(const QVariantMap &station) {
    if(!player) {
        output=std::make_unique<QAudioOutput>(); player=std::make_unique<QMediaPlayer>();
        output->setVolume(level); player->setAudioOutput(output.get());
        connect(player.get(),&QMediaPlayer::playbackStateChanged,this,&Backend::changed);
        connect(player.get(),&QMediaPlayer::metaDataChanged,this,&Backend::changed);
        connect(player.get(),&QMediaPlayer::errorOccurred,this,[this]{ message=player->errorString(); emit changed(); });
    }
    active=station; recent.removeAll(station); recent.prepend(station); while(recent.size()>50) recent.removeLast(); save();
    message.clear(); player->setSource(QUrl(station.value("url_resolved").toString())); player->play(); emit changed();
}
void Backend::play(int index) { if(index>=0 && index<shown.size()) start(shown.at(index).toMap()); }
void Backend::toggle() { if(player) { if(playing()) player->stop(); else {message.clear();player->play();} } else if(!shown.isEmpty()) play(0); }
bool Backend::isFavorite(const QVariantMap &station) const {
    return std::any_of(favorites.begin(), favorites.end(), [&](const QVariant &v) {
        return v.toMap().value("url_resolved").toString() == station.value("url_resolved").toString();
    });
}
void Backend::toggleStationFavorite(const QVariantMap &station) {
    if (station.value("url_resolved").toString().isEmpty()) return;
    if (isFavorite(station)) favorites.removeIf([&](const QVariant &v) {
        return v.toMap().value("url_resolved").toString() == station.value("url_resolved").toString();
    });
    else favorites.prepend(station);
    save(); if(tab==0) browse(tab,filter,nation); else emit changed();
}
void Backend::toggleFavorite() { toggleStationFavorite(active); }
void Backend::addStation(const QString &name,const QString &url) {
    QUrl u(url); if(name.trimmed().isEmpty() || !u.isValid() || !QStringList{"http","https"}.contains(u.scheme()) || u.host().isEmpty()) return;
    QVariantMap s{{"name",name.trimmed()},{"url_resolved",url},{"country",""},{"tags",""},{"favicon",""}};
    if(!favorites.contains(s)) favorites.prepend(s);
    save(); browse(0,{},{});
}

void Backend::moveFavorite(int from, int to) {
    if (tab != 0 || from < 0 || to < 0 || from >= shown.size() || to >= shown.size() || from == to) return;
    const int a = favorites.indexOf(shown[from]), b = favorites.indexOf(shown[to]);
    if (a < 0 || b < 0) return;
    favorites.move(a,b); save(); browse(tab,filter,nation);
}
static QString stationKey(const QVariantMap &station) {
    return station.value("url_resolved").toString();
}
QString Backend::cover(const QVariantMap &station) const {
    return overrides.value(stationKey(station),station.value("favicon")).toString();
}
void Backend::setCover(const QVariantMap &station, const QString &url) {
    const auto key = stationKey(station);
    if (key.isEmpty()) return;
    if (url.isEmpty()) overrides.remove(key);
    else {
        QUrl u = QUrl::fromUserInput(url);
        if (!u.isValid() || !QStringList{"https","http","file"}.contains(u.scheme())) return;
        overrides.insert(key,u.toString());
    }
    save(); emit changed();
}
void Backend::findCovers(const QVariantMap &station) {
    const int request = ++coverGeneration;
    candidates.clear(); emit coversChanged();
    auto add = [this,request](const QUrl &image) {
        if (request != coverGeneration || !QStringList{"http","https"}.contains(image.scheme()) || image.host().isEmpty()) return;
        const QString value = image.toString();
        if (!candidates.contains(value)) { candidates.append(value); emit coversChanged(); }
    };
    add(QUrl(station.value("favicon").toString()));
    const QUrl homepage(station.value("homepage").toString());
    if (QStringList{"http","https"}.contains(homepage.scheme()) && !homepage.host().isEmpty()) {
        QNetworkRequest page(homepage); page.setTransferTimeout(10000);
        page.setRawHeader("User-Agent","radioQ/0.1");
        auto *site = network.get(page);
        connect(site,&QNetworkReply::finished,this,[site,add] {
            if (site->error() == QNetworkReply::NoError) {
                const QString html = QString::fromUtf8(site->read(1024*1024));
                const QRegularExpression tags("<(?:link|meta|img)\\b[^>]*>", QRegularExpression::CaseInsensitiveOption);
                const QRegularExpression attrs("([a-zA-Z:_-]+)\\s*=\\s*([\"']) (.*?)\\2", QRegularExpression::CaseInsensitiveOption);
                auto it = tags.globalMatch(html);
                while(it.hasNext()) {
                    const auto tag = it.next().captured();
                    auto re = attrs; re.setPattern(re.pattern().replace(") (", ")("));
                    QMap<QString,QString> a;
                    auto pairs = re.globalMatch(tag);
                    while(pairs.hasNext()) { auto m=pairs.next(); a[m.captured(1).toLower()]=m.captured(3); }
                    const auto rel=a.value("rel").toLower(), prop=a.value("property").toLower();
                    QString image;
                    if(rel.contains("icon")) image=a.value("href");
                    else if(prop=="og:image" || a.value("name")=="twitter:image") image=a.value("content");
                    else if((a.value("class")+" "+a.value("alt")+" "+a.value("src")).contains("logo",Qt::CaseInsensitive)) image=a.value("src");
                    if(!image.isEmpty()) add(site->url().resolved(QUrl(image.replace("&amp;","&"))));
                }
                add(site->url().resolved(QUrl("/favicon.ico")));
            }
            site->deleteLater();
        });
    }
    QUrl url("https://de1.api.radio-browser.info/json/stations/search");
    QUrlQuery query; query.addQueryItem("name",station.value("name").toString().section('|',0,0).trimmed());
    query.addQueryItem("limit","50"); url.setQuery(query);
    QNetworkRequest req(url); req.setRawHeader("User-Agent","radioQ/0.1"); req.setTransferTimeout(15000);
    auto *reply = network.get(req);
    connect(reply,&QNetworkReply::finished,this,[this,reply,request] {
        if (request == coverGeneration) {
            for (const auto &entry : QJsonDocument::fromJson(reply->readAll()).array()) {
                auto image = entry.toObject().value("favicon").toString();
                QUrl u(image);
                if (QStringList{"http","https"}.contains(u.scheme()) && !candidates.contains(image)) candidates.append(image);
            }
            emit coversChanged();
        }
        reply->deleteLater();
    });
}
