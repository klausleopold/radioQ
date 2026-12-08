#include "backend.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkReply>
#include <QUrlQuery>
#include <QRegularExpression>
#include <QMediaMetaData>
#include <algorithm>
#include <QLocale>
#include <QGuiApplication>
#include <QClipboard>

Backend::Backend(QObject *parent, bool persistent, QNetworkAccessManager *manager)
    : QObject(parent), network(manager ? manager : new QNetworkAccessManager(this)) {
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
QString Backend::playbackStatus() const {
    if (!playbackError.isEmpty()) return playbackError;
    if (livePaused) return tr("Paused");
    if (!player) return tr("Stopped");
    if (player->mediaStatus() == QMediaPlayer::LoadingMedia || player->mediaStatus() == QMediaPlayer::BufferingMedia)
        return tr("Connecting…");
    if (playing()) return tr("Live");
    return tr("Stopped");
}
QString Backend::title() const { return player ? player->metaData().stringValue(QMediaMetaData::Title) : QString(); }
bool Backend::favorite() const { return !active.isEmpty() && isFavorite(active); }
void Backend::save() {
    if (settings) { settings->setValue("covers", overrides); settings->setValue("favorites", favorites); settings->setValue("recent", recent); settings->setValue("volume",level); }
}
void Backend::rememberEdit() {
    undoStack.append({favorites, overrides});
    if (undoStack.size() > 100) undoStack.removeFirst();
    redoStack.clear();
}
void Backend::restoreEdit(const EditState &state) {
    favorites = state.favorites;
    overrides = state.covers;
    save();
    if (tab == 0) browse(tab, filter, nation);
    else emit changed();
}
void Backend::undo() {
    if (!canUndo()) return;
    redoStack.append({favorites, overrides});
    restoreEdit(undoStack.takeLast());
}
void Backend::redo() {
    if (!canRedo()) return;
    undoStack.append({favorites, overrides});
    restoreEdit(redoStack.takeLast());
}
void Backend::copyStreamUrl(const QVariantMap &station) {
    QGuiApplication::clipboard()->setText(station.value("url_resolved").toString());
}
void Backend::cancelSearch() {
    ++generation;
    for (auto *reply : searchReplies) {
        reply->disconnect(this); reply->abort(); reply->deleteLater();
    }
    searchReplies.clear();
    message.clear();
    emit changed();
}
void Backend::setVolume(double value) { level = std::clamp(value,0.,1.); if(output) output->setVolume(level); save(); emit changed(); }
QVariantList Backend::countries() const {
    QVariantList result;
    // ISO 3166-1 includes territories without a dedicated Qt locale.
    const auto codes = QStringLiteral("AD AE AF AG AI AL AM AO AQ AR AS AT AU AW AX AZ BA BB BD BE BF BG BH BI BJ BL BM BN BO BQ BR BS BT BV BW BY BZ CA CC CD CF CG CH CI CK CL CM CN CO CR CU CV CW CX CY CZ DE DJ DK DM DO DZ EC EE EG EH ER ES ET FI FJ FK FM FO FR GA GB GD GE GF GG GH GI GL GM GN GP GQ GR GS GT GU GW GY HK HM HN HR HT HU ID IE IL IM IN IO IQ IR IS IT JE JM JO JP KE KG KH KI KM KN KP KR KW KY KZ LA LB LC LI LK LR LS LT LU LV LY MA MC MD ME MF MG MH MK ML MM MN MO MP MQ MR MS MT MU MV MW MX MY MZ NA NC NE NF NG NI NL NO NP NR NU NZ OM PA PE PF PG PH PK PL PM PN PR PS PT PW PY QA RE RO RS RU RW SA SB SC SD SE SG SH SI SJ SK SL SM SN SO SR SS ST SV SX SY SZ TC TD TF TG TH TJ TK TL TM TN TO TR TT TV TW TZ UA UG UM US UY UZ VA VC VE VG VI VN VU WF WS YE YT ZA ZM ZW").split(' ');
    for (const auto &code : codes) {
        auto territory = QLocale::codeToTerritory(code);
        auto label = territory == QLocale::AnyTerritory ? code : QLocale::territoryToString(territory);
        result.append(QVariantMap{{"code",code},{"label",label}});
    }
    std::sort(result.begin(),result.end(),[](const QVariant &a,const QVariant &b){
        return a.toMap().value("label").toString().localeAwareCompare(b.toMap().value("label").toString()) < 0;
    });
    return result;
}
void Backend::loadRegions(const QString &country) {
    const int request = ++regionGeneration;
    regionList.clear();
    loadingRegions = country.size() == 2;
    emit regionsChanged();
    if (!loadingRegions) return;
    QUrl url("https://de1.api.radio-browser.info/json/states");
    QUrlQuery q; q.addQueryItem("hidebroken", "true"); url.setQuery(q);
    QNetworkRequest req(url); req.setTransferTimeout(15000); req.setRawHeader("User-Agent","radioQ/0.1");
    auto *reply = network->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, request, country] {
        if (request == regionGeneration) {
            loadingRegions = false;
            if (reply->error() == QNetworkReply::NoError) {
                for (const auto &entry : QJsonDocument::fromJson(reply->readAll()).array()) {
                    auto state = entry.toObject();
                    auto name = state.value("name").toString();
                    if (!name.trimmed().isEmpty() && state.value("countrycode").toString() == country && !regionList.contains(name))
                        regionList.append(name);
                }
            }
            emit regionsChanged();
        }
        reply->deleteLater();
    });
}
void Backend::browse(int mode, const QString &query, const QString &country, const QString &region, const QString &genre) {
    tab=mode; filter=query; nation=country; const int request=++generation;
    for (auto *reply : searchReplies) { reply->disconnect(this); reply->abort(); reply->deleteLater(); }
    searchReplies.clear();
    shown.clear(); message.clear();
    if(mode!=1) {
        for(const auto &v : mode==0 ? favorites : recent) {
            auto s=v.toMap();
            if(s.value("name").toString().contains(query,Qt::CaseInsensitive) &&
               (country.isEmpty() || s.value("countrycode").toString()==country)) shown << v;
        }
        emit changed(); return;
    }
    const auto countries = country.split(',', Qt::SkipEmptyParts);
    const auto scopes = countries.isEmpty() ? QStringList{QString()} : countries;
    auto remaining = std::make_shared<int>(scopes.size());
    auto successes = std::make_shared<int>(0);
    message=tr("Searching…"); emit changed();
    for (const auto &scope : scopes) {
        QUrl url("https://de1.api.radio-browser.info/json/stations/search");
        QUrlQuery q; if (!query.isEmpty()) q.addQueryItem("name",query); if (!scope.isEmpty()) q.addQueryItem("countrycode",scope);
        if (!region.isEmpty()) { q.addQueryItem("state",region); q.addQueryItem("stateExact","true"); }
        if (!genre.isEmpty()) { q.addQueryItem("tag",genre); q.addQueryItem("tagExact","true"); }
        q.addQueryItem("hidebroken","true"); q.addQueryItem("order","votes"); q.addQueryItem("reverse","true"); q.addQueryItem("limit","100"); url.setQuery(q);
        QNetworkRequest req(url); req.setRawHeader("User-Agent","radioQ/0.1"); req.setTransferTimeout(15000);
        auto *reply=network->get(req);
        searchReplies.insert(reply);
        connect(reply,&QNetworkReply::finished,this,[this,reply,request,remaining,successes]{
            searchReplies.remove(reply);
            if(request==generation) {
                if(reply->error()==QNetworkReply::NoError) {
                    ++*successes;
                    for(const auto &entry: QJsonDocument::fromJson(reply->readAll()).array()) {
                        auto s=entry.toObject().toVariantMap();
                        if(!s.value("url_resolved").toString().isEmpty()) shown<<s;
                    }
                }
                if (--*remaining == 0) {
                    message = *successes ? QString() : tr("Station directory unavailable");
                    std::stable_sort(shown.begin(),shown.end(),[](const QVariant &a,const QVariant &b){
                        return a.toMap().value("votes").toInt() > b.toMap().value("votes").toInt();
                    });
                    while(shown.size()>100) shown.removeLast();
                    emit changed();
                }
            }
            reply->deleteLater();
        });
    }
}
void Backend::start(const QVariantMap &station) {
    livePaused = false;
    if(!player) {
        output=std::make_unique<QAudioOutput>(); player=std::make_unique<QMediaPlayer>();
        output->setVolume(level); player->setAudioOutput(output.get());
        connect(player.get(),&QMediaPlayer::playbackStateChanged,this,&Backend::changed);
        connect(player.get(),&QMediaPlayer::metaDataChanged,this,&Backend::changed);
        connect(player.get(),&QMediaPlayer::mediaStatusChanged,this,&Backend::changed);
        connect(player.get(),&QMediaPlayer::errorOccurred,this,[this]{ playbackError=player->errorString(); emit changed(); });
    }
    active=station; recent.removeAll(station); recent.prepend(station); while(recent.size()>50) recent.removeLast(); save();
    playbackError.clear(); player->setSource(QUrl(station.value("url_resolved").toString())); player->play(); emit changed();
}
void Backend::play(int index) {
    if (index < 0 || index >= shown.size()) return;
    playbackQueue = shown;
    playbackIndex = index;
    start(playbackQueue.at(index).toMap());
}
void Backend::resume() {
    if (playing()) return;
    if (!player) { if (!shown.isEmpty()) play(0); return; }
    livePaused = false;
    playbackError.clear();
    player->play();
    emit changed();
}
void Backend::pause() {
    if (!playing()) return;
    // For live radio, resume at the live edge rather than buffering a pause.
    livePaused = true;
    player->stop();
    emit changed();
}
void Backend::stop() {
    livePaused = false;
    if (player) player->stop();
    emit changed();
}
void Backend::toggle() { if (playing()) stop(); else resume(); }
void Backend::next() {
    if (canNext()) start(playbackQueue.at(++playbackIndex).toMap());
}
void Backend::previous() {
    if (canPrevious()) start(playbackQueue.at(--playbackIndex).toMap());
}
bool Backend::isFavorite(const QVariantMap &station) const {
    return std::any_of(favorites.begin(), favorites.end(), [&](const QVariant &v) {
        return v.toMap().value("url_resolved").toString() == station.value("url_resolved").toString();
    });
}
void Backend::toggleStationFavorite(const QVariantMap &station) {
    if (station.value("url_resolved").toString().isEmpty()) return;
    rememberEdit();
    if (isFavorite(station)) favorites.removeIf([&](const QVariant &v) {
        return v.toMap().value("url_resolved").toString() == station.value("url_resolved").toString();
    });
    else favorites.prepend(station);
    save(); if(tab==0) browse(tab,filter,nation); else emit changed();
}
void Backend::toggleFavorite() { toggleStationFavorite(active); }
bool Backend::addStation(const QString &name,const QString &url) {
    QUrl u(url); if(name.trimmed().isEmpty() || !u.isValid() || !QStringList{"http","https"}.contains(u.scheme()) || u.host().isEmpty()) return false;
    QVariantMap s{{"name",name.trimmed()},{"url_resolved",url},{"country",""},{"tags",""},{"favicon",""}};
    if (isFavorite(s)) return false;
    rememberEdit(); favorites.prepend(s);
    save(); browse(0,{},{}); return true;
}

void Backend::moveFavorite(int from, int to) {
    if (tab != 0 || from < 0 || to < 0 || from >= shown.size() || to >= shown.size() || from == to) return;
    const int a = favorites.indexOf(shown[from]), b = favorites.indexOf(shown[to]);
    if (a < 0 || b < 0) return;
    rememberEdit(); favorites.move(a,b); save(); browse(tab,filter,nation);
}
static QString stationKey(const QVariantMap &station) {
    return station.value("url_resolved").toString();
}
QString Backend::cover(const QVariantMap &station) const {
    return overrides.value(stationKey(station),station.value("favicon")).toString();
}
bool Backend::setCover(const QVariantMap &station, const QString &url) {
    const auto key = stationKey(station);
    if (key.isEmpty()) return false;
    QString value;
    if (!url.isEmpty()) {
        QUrl u = QUrl::fromUserInput(url);
        if (!u.isValid() || !QStringList{"https","http","file"}.contains(u.scheme())) return false;
        value = u.toString();
    }
    if (overrides.value(key).toString() == value) return true;
    rememberEdit();
    if (value.isEmpty()) overrides.remove(key);
    else overrides.insert(key,value);
    save(); emit changed(); return true;
}
static bool webUrl(const QUrl &url) {
    return url.isValid() && (url.scheme() == "http" || url.scheme() == "https") && !url.host().isEmpty();
}

bool Backend::isWebUrl(const QString &url) const {
    return webUrl(QUrl(url, QUrl::StrictMode));
}

static QList<QUrl> websiteImages(const QString &html, const QUrl &base) {
    static const QRegularExpression tags("<(link|meta|img)\\b[^>]*>", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression attrs("([a-zA-Z0-9:_-]+)\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)'|([^\\s>\"']+))",
                                          QRegularExpression::CaseInsensitiveOption);
    QList<QUrl> logos, icons, previews;
    auto it = tags.globalMatch(html);
    while (it.hasNext()) {
        const auto tag = it.next();
        const auto kind = tag.captured(1).toLower();
        QMap<QString,QString> a;
        auto pairs = attrs.globalMatch(tag.captured());
        while (pairs.hasNext()) {
            const auto m = pairs.next();
            a[m.captured(1).toLower()] = !m.captured(2).isNull() ? m.captured(2) :
                !m.captured(3).isNull() ? m.captured(3) : m.captured(4);
        }
        auto append = [&](QList<QUrl> &list, QString image) {
            if (image.trimmed().isEmpty()) return false;
            auto url = base.resolved(QUrl(image.trimmed().replace("&amp;", "&")));
            if (!webUrl(url)) return false;
            if (!list.contains(url)) list.append(url);
            return true;
        };
        if (kind == "img") {
            const auto hints = a.value("id") + " " + a.value("class") + " " + a.value("alt") +
                " " + a.value("src") + " " + a.value("data-src");
            if (hints.contains("logo", Qt::CaseInsensitive)) {
                if (!append(logos, a.value("data-src"))) append(logos, a.value("src"));
            }
        } else if (kind == "link" && a.value("rel").contains("icon", Qt::CaseInsensitive)) {
            append(icons, a.value("href"));
        } else if (kind == "meta") {
            const auto prop = a.value("property").toLower();
            if (prop == "og:logo") append(logos, a.value("content"));
            else if (prop == "og:image" || prop == "og:image:secure_url" ||
                     prop == "twitter:image" || a.value("name").toLower() == "twitter:image")
                append(previews, a.value("content"));
        }
    }
    // Explicit logos are stronger matches than icons or social preview images.
    if (logos.isEmpty() && icons.isEmpty() && previews.isEmpty())
        icons.append(base.resolved(QUrl("/favicon.ico")));
    return logos + icons + previews;
}

void Backend::findCovers(const QVariantMap &station, const QString &keywords) {
    const QString term = keywords.trimmed().isEmpty() ? station.value("name").toString().section('|',0,0).trimmed() : keywords.trimmed();
    const int request = ++coverGeneration;
    candidates.clear(); emit coversChanged();
    auto add = [this,request](const QUrl &image) {
        if (request != coverGeneration || !webUrl(image)) return;
        const QString value = image.toString();
        if (!candidates.contains(value)) { candidates.append(value); emit coversChanged(); }
    };
    // Keep the directory and Wikimedia as alternatives, but start them only
    // after the official station website has been checked.
    auto alternatives = [this,request,add,station,term,keywords] {
        if (request != coverGeneration) return;
        add(QUrl(station.value("favicon").toString()));
        if (term.isEmpty()) return;
        QUrl commons("https://commons.wikimedia.org/w/api.php");
        QUrlQuery q;
        for (const auto &pair : QList<QPair<QString,QString>>{
            {"action","query"},{"generator","search"},{"gsrsearch",keywords.trimmed().isEmpty() ? term + " logo" : term},
            {"gsrnamespace","6"},{"gsrlimit","30"},{"prop","imageinfo"},
            {"iiprop","url"},{"iiurlwidth","256"},{"format","json"}})
            q.addQueryItem(pair.first,pair.second);
        commons.setQuery(q);
        QNetworkRequest req(commons);
        req.setRawHeader("User-Agent","radioQ/1.0"); req.setTransferTimeout(15000);
        auto *images = network->get(req);
        connect(images,&QNetworkReply::finished,this,[images,add] {
            if (images->error()==QNetworkReply::NoError) {
                auto pages=QJsonDocument::fromJson(images->readAll()).object().value("query").toObject().value("pages").toObject();
                for (const auto &page : pages) {
                    auto info=page.toObject().value("imageinfo").toArray();
                    if (!info.isEmpty()) add(QUrl(info.first().toObject().value("thumburl").toString()));
                }
            }
            images->deleteLater();
        });
        QUrl directory("https://de1.api.radio-browser.info/json/stations/search");
        QUrlQuery query; query.addQueryItem("name",term);
        query.addQueryItem("limit","50"); directory.setQuery(query);
        QNetworkRequest search(directory); search.setRawHeader("User-Agent","radioQ/1.0"); search.setTransferTimeout(15000);
        auto *reply = network->get(search);
        connect(reply,&QNetworkReply::finished,this,[reply,add] {
            if (reply->error()==QNetworkReply::NoError) {
                for (const auto &entry : QJsonDocument::fromJson(reply->readAll()).array())
                    add(QUrl(entry.toObject().value("favicon").toString()));
            }
            reply->deleteLater();
        });
    };
    const QUrl homepage(station.value("homepage").toString());
    if (!webUrl(homepage)) { alternatives(); return; }
    QNetworkRequest page(homepage); page.setTransferTimeout(10000);
    page.setRawHeader("User-Agent","radioQ/1.0");
    auto *site = network->get(page);
    connect(site,&QNetworkReply::finished,this,[this,site,request,add,alternatives] {
        if (request == coverGeneration && site->error() == QNetworkReply::NoError) {
            const QString html = QString::fromUtf8(site->read(1024*1024));
            for (const auto &image : websiteImages(html, site->url())) add(image);
        }
        site->deleteLater();
        alternatives();
    });
}
