#include <QDir>
#include <QDataStream>
#include "commands.h"
#include <QBuffer>
#include <QImage>
#include <QQmlNetworkAccessManagerFactory>
#include <QDesktopServices>
#include <QTimer>
#include <QUrlQuery>
#include <QTcpServer>
#include <QTcpSocket>
#include <cstring>
#include <QStandardPaths>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QPalette>
#include <QScopeGuard>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "theme.h"
#include "translator.h"
#include "shortcutkeys.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

// Controlled asynchronous replies let the test verify actual request ordering
// without contacting station websites or public image services.
class CoverReply : public QNetworkReply {
public:
    CoverReply(const QNetworkRequest &request, QByteArray body, bool ok, int delay, QObject *parent)
        : QNetworkReply(parent), body(std::move(body)) {
        setRequest(request);
        setUrl(request.url());
        open(QIODevice::ReadOnly);
        QTimer::singleShot(delay, this, [this, ok] {
            if (!ok) setError(ContentNotFoundError, "Not found");
            setFinished(true);
            emit readyRead();
            emit finished();
        });
    }
    void abort() override {}
    qint64 bytesAvailable() const override { return body.size() - offset + QNetworkReply::bytesAvailable(); }
protected:
    qint64 readData(char *data, qint64 max) override {
        const auto size = qMin(max, qint64(body.size() - offset));
        if (!size) return -1;
        std::memcpy(data, body.constData() + offset, size);
        offset += size;
        return size;
    }
private:
    QByteArray body;
    qint64 offset = 0;
};

class CoverNetwork : public QNetworkAccessManager {
public:
    QList<QUrl> requests;
    bool multipleLogos = false;
    QByteArray directoryStations;
protected:
    QNetworkReply *createRequest(Operation operation, const QNetworkRequest &request, QIODevice *outgoing) override {
        const auto url = request.url();
        if (url.scheme() == "data" || url.scheme() == "qrc")
            return QNetworkAccessManager::createRequest(operation, request, outgoing);
        requests << url;
        QByteArray body;
        bool ok = true;
        int delay = 0;
        if (url.host() == "station.example") {
            delay = 50;
            if (url.path() == "/missing") ok = false;
            else if (url.path() == "/empty") body = "<html>No image</html>";
            else body = R"HTML(<meta property="og:image" content="/social.jpg"><link rel="icon" href="/icon.png"><img class="station-logo" data-src="../media/logo.svg" src="/placeholder.png"><img src="/ordinary.jpg"><img id="logo" src="//station.example/second.svg">)HTML";
        } else if (url.host() == "commons.wikimedia.org") {
            body = R"JSON({"query":{"pages":{"1":{"imageinfo":[{"thumburl":"https://images.example/commons.png"}]}}}})JSON";
        } else if (url.host() == "de1.api.radio-browser.info") {
            body = R"JSON([{"favicon":"https://images.example/directory.png"}])JSON";
            if (!directoryStations.isEmpty())
                body = directoryStations;
            else if (multipleLogos)
                body = R"JSON([{"favicon":"https://images.example/one.png"},{"favicon":"https://images.example/two.png"},{"favicon":"https://images.example/three.png"},{"favicon":"https://images.example/four.png"},{"favicon":"https://images.example/five.png"}])JSON";
        } else if (url.host() == "images.example") {
            QImage image(16, 16, QImage::Format_RGB32);
            image.fill(Qt::red);
            QBuffer buffer(&body);
            buffer.open(QIODevice::WriteOnly);
            image.save(&buffer, "PNG");
        } else ok = false;
        return new CoverReply(request, body, ok, delay, this);
    }
};

class CoverNetworkFactory : public QQmlNetworkAccessManagerFactory {
public:
    QNetworkAccessManager *create(QObject *parent) override {
        auto *manager = new CoverNetwork;
        manager->setParent(parent);
        return manager;
    }
};

} // namespace

class radioQTests : public QObject {
    Q_OBJECT

private:
    QUrl lastOpenedUrl;
    Q_INVOKABLE void captureUrl(const QUrl &url) { lastOpenedUrl = url; }

private slots:
    void initTestCase() { QCoreApplication::setOrganizationName("radioQ-tests"); QCoreApplication::setOrganizationDomain("test.local"); QQuickStyle::setStyle("Material"); QStandardPaths::setTestModeEnabled(true); }

    void primaryActionCounts() {
        Backend backend(nullptr, false);
        backend.addStation("Example", "https://example.org/radio");
        QCOMPARE(backend.stations().size(), 1);
        backend.addStation("Invalid", "file:///tmp/test");
        QCOMPARE(backend.stations().size(), 1);
        backend.setVolume(2);
        QCOMPARE(backend.volume(), 1.);
    }

    void favoritesAndCovers() {
        Backend backend(nullptr, false);
        backend.addStation("A", "https://example.org/a");
        backend.addStation("B", "https://example.org/b");
        backend.moveFavorite(0,1);
        QCOMPARE(backend.stations().first().toMap().value("name").toString(), QString("A"));
        auto station = backend.stations().first().toMap();
        backend.setCover(station,"https://example.org/logo.png");
        QCOMPARE(backend.cover(station), QString("https://example.org/logo.png"));
        backend.setCover(station,"");
        QVERIFY(backend.cover(station).isEmpty());
    }

    void editsCanBeUndone() {
        Backend backend(nullptr, false);
        QVERIFY(backend.addStation("A", "https://example.org/a"));
        QVERIFY(!backend.addStation("Duplicate", "https://example.org/a"));
        QVERIFY(backend.addStation("B", "https://example.org/b"));
        const auto station = backend.stations().first().toMap();
        QVERIFY(backend.setCover(station, "https://example.org/logo.png"));
        backend.toggleStationFavorite(station);
        QCOMPARE(backend.stations().size(), 1);
        backend.undo();
        QVERIFY(backend.isFavorite(station));
        QCOMPARE(backend.cover(station), QString("https://example.org/logo.png"));
        backend.undo();
        QVERIFY(backend.cover(station).isEmpty());
        backend.redo();
        QCOMPARE(backend.cover(station), QString("https://example.org/logo.png"));
        backend.redo();
        QVERIFY(!backend.isFavorite(station));
    }

    void stableStationIdsAndImport() {
        Backend backend(nullptr, false);
        QVERIFY(backend.addStation("A", "https://example.org/a"));
        auto station = backend.stations().first().toMap();
        const auto id = backend.stationId(station);
        QVERIFY(!id.isEmpty());
        QVERIFY(backend.setCover(station,"https://example.org/logo.svg"));
        QVERIFY(backend.editStation(station,"Renamed","https://example.org/new","https://example.org"));
        station = backend.stations().first().toMap();
        QCOMPARE(backend.stationId(station),id);
        QCOMPARE(backend.cover(station),QString("https://example.org/logo.svg"));
        QVERIFY(!backend.importFavorites({QVariantMap{{"name","B"},{"url_resolved","https://example.org/b"}}, QVariantMap{{"name","invalid"}}}));
        QCOMPARE(backend.stations().size(),1);
        QVERIFY(backend.importFavorites({QVariantMap{{"name","B"},{"url_resolved","https://example.org/b"}}}));
        QCOMPARE(backend.stations().size(),2);
        backend.undo();
        QCOMPARE(backend.stations().size(),1);
    }

    void websiteLogosComeFirst() {
        CoverNetwork network;
        Backend backend(nullptr, false, &network);
        const QVariantMap station{{"name", "Example"}, {"homepage", "https://station.example/radio/index"},
                                  {"favicon", "https://images.example/saved.png"}};
        backend.findCovers(station);
        // Until the site answers, no external catalogue request should run.
        QCOMPARE(network.requests, QList<QUrl>{QUrl("https://station.example/radio/index")});
        QTRY_VERIFY(backend.covers().contains("https://images.example/directory.png"));
        QTRY_VERIFY(backend.covers().contains("https://images.example/commons.png"));
        const auto covers = backend.covers();
        QCOMPARE(covers.first().toString(), QString("https://station.example/media/logo.svg"));
        QCOMPARE(covers.at(1).toString(), QString("https://station.example/second.svg"));
        QVERIFY(covers.contains("https://station.example/social.jpg"));
        QVERIFY(covers.contains("https://station.example/icon.png"));
        QVERIFY(covers.contains("https://images.example/saved.png"));
        QVERIFY(!covers.contains("https://station.example/ordinary.jpg"));

        // Failed or empty websites must not prevent alternative image searches.
        for (const QString page : {"missing", "empty", ""}) {
            network.requests.clear();
            auto other = station;
            other["homepage"] = page.isEmpty() ? "" : "https://station.example/" + page;
            backend.findCovers(other, "Custom search");
            QTRY_VERIFY(backend.covers().contains("https://images.example/directory.png"));
            QTRY_VERIFY(backend.covers().contains("https://images.example/commons.png"));
            QCOMPARE(network.requests.size(), page.isEmpty() ? 2 : 3);
        }

        // An outdated homepage response cannot add images or start searches.
        network.requests.clear();
        backend.findCovers(station);
        backend.findCovers({{"name", "Other"}});
        QTRY_VERIFY(backend.covers().contains("https://images.example/directory.png"));
        QTest::qWait(100);
        QCOMPARE(network.requests.size(), 3);
        QVERIFY(!backend.covers().contains("https://station.example/media/logo.svg"));
    }

    void themeModes() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        theme.setMode("light");
        QVERIFY(theme.light());
        QCOMPARE(theme.background(), QColor("#f7f8fa"));
        theme.setMode("dark");
        QVERIFY(!theme.light());
        QCOMPARE(theme.background(), QColor("#191c23"));
        theme.setMode("invalid");
        QCOMPARE(theme.mode(), QString("dark"));
        theme.setMode("system");
        QCOMPARE(theme.mode(), QString("system"));
    }

    void themeFallsBackToSystemPalette() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.mode(), QString("system"));
        const auto original = qGuiApp->palette();
        const auto restore = qScopeGuard([&] { qGuiApp->setPalette(original); });
        QPalette palette = original;
        QColor background = theme.light() ? QColor("#fafafa") : QColor("#202020");
        palette.setColor(QPalette::Window, background);
        palette.setColor(QPalette::WindowText, theme.light() ? Qt::black : Qt::white);
        palette.setColor(QPalette::Accent, QColor("#123456"));
        QSignalSpy changes(&theme, &Theme::changed);
        qGuiApp->setPalette(palette);
        QTRY_VERIFY(changes.count() > 0);
        QCOMPARE(theme.background(), background);
        QCOMPARE(theme.accent(), QColor("#123456"));
        theme.setMode("dark");
        QCOMPARE(theme.background(), QColor("#191c23"));
        theme.setMode("omarchy"); // Existing saved choice migrates to system.
        QCOMPARE(theme.mode(), QString("system"));
        QCOMPARE(theme.accent(), QColor("#123456"));
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
        theme.setMode("dark");
        QCOMPARE(theme.background(), QColor("#191c23"));
        theme.setMode("system");
        QCOMPARE(theme.accent(), QColor("#112233"));
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorLanguageModes() {
        QTemporaryDir dir;
        QVERIFY(write(dir.filePath("language"), "de\n"));
        Translator translator(dir.filePath("language"));
        QCOMPARE(translator.translate("Main", "Settings"), QString("Einstellungen"));
        translator.setMode("en");
        QCOMPARE(translator.translate("Main", "Settings"), QString("Settings"));
        translator.setMode("de");
        QCOMPARE(translator.translate("Main", "Settings"), QString("Einstellungen"));
        QVERIFY(write(dir.filePath("language"), "en\n"));
        translator.setMode("system");
        QCOMPARE(translator.translate("Main", "Settings"), QString("Settings"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void stationDoubleClick_data() {
        QTest::addColumn<int>("mode");
        QTest::newRow("favorites") << 0;
        QTest::newRow("discover") << 1;
        QTest::newRow("recent") << 2;
    }

    void stationDoubleClick() {
        QFETCH(int, mode);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Translator translator(dir.path() + "/language");
        Theme theme(dir.path());
        // A local endpoint keeps media requests off the public internet.
        // This test verifies activation, not audio decoding.
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            while (auto *socket = server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, socket, [socket] {
                    if (!socket->peek(socket->bytesAvailable()).contains("\r\n\r\n")) return;
                    socket->readAll();
                    socket->write("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                    socket->disconnectFromHost();
                });
            }
        });
        const QString base = QString("http://127.0.0.1:%1/").arg(server.serverPort());
        CoverNetwork network;
        network.directoryStations = QJsonDocument(QJsonArray{
            QJsonObject{{"name", "Directory A"}, {"url_resolved", base + "a"}},
            QJsonObject{{"name", "Directory B"}, {"url_resolved", base + "b"}}
        }).toJson();
        Backend backend(nullptr, false, &network);
        QVERIFY(backend.addStation("Station A", base + "a"));
        QVERIFY(backend.addStation("Station B", base + "b"));
        if (mode == 2) {
            backend.play(0);
            backend.play(1);
            backend.stop();
        }
        CoverNetworkFactory factory;
        ShortcutKeys shortcutKeys;
        QQmlApplicationEngine engine;
        engine.setNetworkAccessManagerFactory(&factory);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("shortcutKeys", &shortcutKeys);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        auto *stations = item(window->contentItem(), "stations");
        QVERIFY(stations);
        stations->forceActiveFocus();
        QTest::keyClick(window, static_cast<Qt::Key>(Qt::Key_1 + mode));
        QTRY_COMPARE(window->property("mode").toInt(), mode);
        QTRY_COMPARE(stations->property("count").toInt(), 2);
        QTRY_VERIFY(!window->property("restoringSelection").toBool());
        const auto before = backend.current();
        const auto expected = backend.stations().at(1).toMap();
        const auto favorites = backend.savedFavorites();
        const auto point = stations->mapToScene(QPointF(160, 46 + 20)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
        QTRY_COMPARE(stations->property("currentIndex").toInt(), 1);
        QCOMPARE(backend.current(), before);
        auto *row = stations->property("currentItem").value<QQuickItem *>();
        QVERIFY(row);
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier,
                           row->mapToScene(QPointF(160, 20)).toPoint());
        QTRY_COMPARE(backend.current(), expected);
        QVERIFY(stations->hasActiveFocus());
        QCOMPARE(backend.savedFavorites(), favorites);
        QCOMPARE(window->property("dragFrom").toInt(), -1);

        // The keyboard still activates the selected row.
        QTest::keyClick(window, Qt::Key_Up);
        QTRY_COMPARE(stations->property("currentIndex").toInt(), 0);
        const auto keyboardStation = backend.stations().first().toMap();
        QCOMPARE(backend.current(), expected);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(backend.current(), keyboardStation);
        backend.stop();
    }

    void discoverBrowse_data() {
        QTest::addColumn<QByteArray>("language");
        QTest::addColumn<QString>("browseLabel");
        QTest::addColumn<QString>("trendingLabel");
        QTest::addColumn<QString>("resultsLabel");
        QTest::newRow("english") << QByteArray("en") << QString("Browse") << QString("Trending") << QString("Search results");
        QTest::newRow("german") << QByteArray("de") << QString("Stöbern") << QString("Im Trend") << QString("Suchergebnisse");
        QTest::newRow("danish") << QByteArray("da") << QString("Gå på opdagelse") << QString("I fremgang") << QString("Søgeresultater");
    }

    void discoverBrowse() {
        QFETCH(QByteArray, language);
        QFETCH(QString, browseLabel);
        QFETCH(QString, trendingLabel);
        QFETCH(QString, resultsLabel);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(write(dir.path() + "/language", language + '\n'));
        Translator translator(dir.path() + "/language");
        QVERIFY(QCoreApplication::installTranslator(&translator));
        Theme theme(dir.path());
        theme.setMode(language == "en" ? "light" : "dark");
        CoverNetwork network;
        // Every ranking has a different winner; the fixture arrives in neither
        // click nor trend order, and Random must leave its server order intact.
        network.directoryStations = QJsonDocument(QJsonArray{
            QJsonObject{{"name", "Votes"}, {"url_resolved", "https://example.invalid/votes"}, {"votes", 90}, {"clickcount", 3}, {"clicktrend", -5}},
            QJsonObject{{"name", "Trend"}, {"url_resolved", "https://example.invalid/trend"}, {"votes", 20}, {"clickcount", 12}, {"clicktrend", 7}},
            QJsonObject{{"name", "Clicks"}, {"url_resolved", "https://example.invalid/clicks"}, {"votes", 40}, {"clickcount", 80}, {"clicktrend", 3}}
        }).toJson();
        Backend backend(nullptr, false, &network);
        CoverNetworkFactory factory;
        ShortcutKeys shortcutKeys;
        QQmlApplicationEngine engine;
        engine.setNetworkAccessManagerFactory(&factory);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("shortcutKeys", &shortcutKeys);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(520, 320);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        auto *stations = item(window->contentItem(), "stations");
        auto *search = item(window->contentItem(), "stationSearch");
        auto *heading = item(window->contentItem(), "discoverHeading");
        auto *picker = item(window->contentItem(), "browseView");
        auto *menu = window->findChild<QObject *>("browseViewMenu");
        QVERIFY(stations && search && heading && picker && menu);
        auto lastSearch = [&] {
            for (auto it = network.requests.crbegin(); it != network.requests.crend(); ++it)
                if (it->path() == "/json/stations/search") return QUrlQuery(*it);
            return QUrlQuery();
        };
        auto firstStation = [&] {
            return backend.stations().value(0).toMap().value("name").toString();
        };

        QVERIFY(!picker->isVisible());
        stations->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_2);
        QTRY_COMPARE(firstStation(), QString("Clicks"));
        QCOMPARE(lastSearch().queryItemValue("order"), QString("clickcount"));
        QCOMPARE(lastSearch().queryItemValue("hidebroken"), QString("true"));
        QCOMPARE(heading->property("text").toString(), browseLabel);

        QTest::keyClick(window, Qt::Key_F6);
        QTRY_VERIFY(search->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_F6);
        QTRY_VERIFY(picker->hasActiveFocus() && picker->property("visualFocus").toBool());
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(menu->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QTRY_VERIFY(picker->hasActiveFocus());
        QTRY_COMPARE(firstStation(), QString("Trend"));
        QVERIFY(picker->property("text").toString().startsWith(trendingLabel));

        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(menu->property("opened").toBool());
        const auto beforeEscape = network.requests.size();
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QTRY_VERIFY(picker->hasActiveFocus());
        QCOMPARE(network.requests.size(), beforeEscape);

        // Configure filters through the same properties used by the pickers.
        QVERIFY(window->setProperty("countryScope", "AT"));
        QVERIFY(window->setProperty("regionScope", "Vienna"));
        QVERIFY(window->setProperty("genreScope", "jazz"));
        QTest::keyClick(window, Qt::Key_F6, Qt::ShiftModifier);
        QTRY_VERIFY(search->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_F);
        QTest::keyClick(window, Qt::Key_M);
        QTest::keyClick(window, Qt::Key_4);
        QTRY_COMPARE(lastSearch().queryItemValue("name"), QString("fm4"));
        QTRY_COMPARE(firstStation(), QString("Votes"));
        QCOMPARE(lastSearch().queryItemValue("order"), QString("votes"));
        QCOMPARE(lastSearch().queryItemValue("countrycode"), QString("AT"));
        QCOMPARE(lastSearch().queryItemValue("state"), QString("Vienna"));
        QCOMPARE(lastSearch().queryItemValue("tag"), QString("jazz"));
        QVERIFY(!picker->isVisible());
        QCOMPARE(heading->property("text").toString(), resultsLabel);

        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(stations->hasActiveFocus());
        QTRY_COMPARE(firstStation(), QString("Trend"));
        QCOMPARE(lastSearch().queryItemValue("order"), QString("clicktrend"));
        QVERIFY(!lastSearch().hasQueryItem("name"));
        QCOMPARE(lastSearch().queryItemValue("countrycode"), QString("AT"));
        QCOMPARE(lastSearch().queryItemValue("state"), QString("Vienna"));
        QCOMPARE(lastSearch().queryItemValue("tag"), QString("jazz"));

        // Emptying the field with Backspace, not just Escape, returns to Browse.
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        QTRY_VERIFY(search->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_J);
        QTRY_COMPARE(lastSearch().queryItemValue("name"), QString("j"));
        QTest::keyClick(window, Qt::Key_Backspace);
        QTRY_COMPARE(lastSearch().queryItemValue("order"), QString("clicktrend"));
        QVERIFY(picker->isVisible());
        QTRY_COMPARE(firstStation(), QString("Trend"));

        const auto point = picker->mapToScene(QPointF(picker->width()/2, picker->height()/2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
        QTRY_VERIFY(menu->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(lastSearch().queryItemValue("order"), QString("votes"));
        QTRY_COMPARE(firstStation(), QString("Votes"));
        QTRY_VERIFY(!menu->property("visible").toBool() && picker->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(menu->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(lastSearch().queryItemValue("order"), QString("random"));
        QTRY_COMPARE(backend.stations().size(), 3);
        QCOMPARE(firstStation(), QString("Votes"));
        QVERIFY(!lastSearch().hasQueryItem("reverse"));
        QTRY_VERIFY(!menu->property("visible").toBool() && picker->hasActiveFocus());
        const auto beforeShuffle = network.requests.size();
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(menu->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QTRY_VERIFY(picker->hasActiveFocus());
        QTRY_COMPARE(network.requests.size(), beforeShuffle + 1);
        QCOMPARE(lastSearch().queryItemValue("order"), QString("random"));
        QVERIFY(backend.current().isEmpty());
        QVERIFY(backend.savedFavorites().isEmpty());
        QVERIFY(picker->mapToScene(QPointF(picker->width(), picker->height())).x() < window->width());
        QVERIFY(stations->height() >= 46);
        const auto frame = window->grabWindow();
        QVERIFY(!frame.isNull());
        const auto capture = qEnvironmentVariable("RADIOQ_TEST_CAPTURE_DIR");
        if (!capture.isEmpty())
            QVERIFY(frame.save(capture + "/browse-" + QString::fromLatin1(language) + ".png"));
    }

    void nowPlayingFooter() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Translator translator(dir.path() + "/language");
        Theme theme(dir.path());
        // Real silent audio and metadata on loopback. Recognize radioQ's
        // short-lived metadata request separately from Qt Multimedia's audio.
        QByteArray wav;
        QDataStream data(&wav, QIODevice::WriteOnly);
        data.setByteOrder(QDataStream::LittleEndian);
        const quint32 bytes = 8000 * 2 * 60;
        data.writeRawData("RIFF", 4); data << quint32(36 + bytes);
        data.writeRawData("WAVEfmt ", 8);
        data << quint32(16) << quint16(1) << quint16(1) << quint32(8000)
             << quint32(16000) << quint16(2) << quint16(16);
        data.writeRawData("data", 4); data << bytes;
        wav.append(QByteArray(bytes, '\0'));
        const QString song = "An Artist - A rather long song title";
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            while (auto *socket = server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
                connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
                    if (!socket->peek(socket->bytesAvailable()).contains("\r\n\r\n")) return;
                    const auto req = socket->readAll();
                    QByteArray body = wav, headers = "Content-Type: audio/wav\r\n";
                    if (req.toLower().contains("user-agent: radioq\r\n")) {
                        body = QByteArray(8, 'a');
                        if (req.startsWith("GET /one ")) {
                            QByteArray metadata = "StreamTitle='" + song.toUtf8() + "';";
                            const int size = (metadata.size() + 15) / 16;
                            metadata.append(QByteArray(size * 16 - metadata.size(), '\0'));
                            body += char(size) + metadata;
                        } else body += char(0);
                        headers = "Content-Type: audio/mpeg\r\nicy-metaint: 8\r\n";
                    }
                    socket->write("HTTP/1.1 200 OK\r\nConnection: close\r\n" + headers
                                  + "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                    socket->disconnectFromHost();
                });
            }
        });
        Backend backend(nullptr, false);
        backend.setVolume(0);
        const QString base = QString("http://127.0.0.1:%1/").arg(server.serverPort());
        QVERIFY(backend.addStation("No title station", base + "two"));
        QVERIFY(backend.addStation("Music station", base + "one"));
        CoverNetworkFactory factory;
        ShortcutKeys shortcutKeys;
        QQmlApplicationEngine engine;
        engine.setNetworkAccessManagerFactory(&factory);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("shortcutKeys", &shortcutKeys);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *track = item(window->contentItem(), "footerTrack");
        auto *station = item(window->contentItem(), "footerStation");
        auto *list = item(window->contentItem(), "stations");
        auto *play = item(window->contentItem(), "playButton");
        auto *volume = item(window->contentItem(), "footerVolume");
        QVERIFY(track && station && list && play && volume);
        QVERIFY(!track->isVisible());
        backend.play(0);
        QTRY_VERIFY(backend.playing());
        QTRY_COMPARE(backend.title(), song);
        QTRY_VERIFY(track->isVisible());
        QCOMPARE(track->property("text").toString(), song);
        QCOMPARE(executeCommand(backend, {"status"}).value("data").toObject().value("title").toString(), song);
        // Browsing a second station doesn't change the live title.
        list->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_COMPARE(list->property("currentIndex").toInt(), 1);
        QCOMPARE(backend.title(), song);

        for (const int width : {820, 520}) {
            window->resize(width, 460);
            QTRY_COMPARE(window->width(), width);
            QTRY_VERIFY(volume->mapToScene(QPointF(volume->width(), 0)).x() < width - 20);
            QTRY_VERIFY(track->width() >= 60);
            QTRY_VERIFY(track->mapToScene(QPointF(0, 0)).x() >=
                        station->mapToScene(QPointF(station->width(), 0)).x());
            QTRY_VERIFY(track->mapToScene(QPointF(track->width(), 0)).x() <= play->mapToScene(QPointF(0, 0)).x());
            QTest::qWait(100); // Render a polished frame after the layout changed.
            const auto image = window->grabWindow();
            QVERIFY(!image.isNull());
            if (qEnvironmentVariableIsSet("RADIOQ_TEST_CAPTURE_DIR")) {
                QVERIFY(image.save(qEnvironmentVariable("RADIOQ_TEST_CAPTURE_DIR") +
                                   QString("/footer-%1.png").arg(width)));
            }
        }
        // Switching via keyboard to a station with no title clears the
        // current metadata; the stop button remains keyboard accessible.
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(backend.current().value("name").toString(), QString("No title station"));
        QTRY_VERIFY(backend.playing());
        QTRY_VERIFY(backend.title().isEmpty());
        QTRY_VERIFY(!track->isVisible());
        QTest::keyClick(window, Qt::Key_F6, Qt::ShiftModifier);
        QTRY_VERIFY(play->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(!backend.playing());
        QVERIFY(backend.title().isEmpty());
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        CoverNetwork coverNetwork;
        coverNetwork.multipleLogos = true;
        Backend backend(nullptr, false, &coverNetwork);
        CoverNetworkFactory coverFactory;

        ShortcutKeys shortcutKeys;
        QQmlApplicationEngine engine;
        engine.setNetworkAccessManagerFactory(&coverFactory);
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("shortcutKeys", &shortcutKeys);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        QVERIFY(item(window->contentItem(), "stations"));
        QVERIFY(item(window->contentItem(), "playButton"));
        backend.addStation("Test station", "https://example.invalid/radio");
        auto *stations = item(window->contentItem(), "stations");
        QTRY_COMPARE(stations->property("count").toInt(), 1);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          stations->mapToScene(QPointF(160, 20)).toPoint());
        QVERIFY(backend.current().isEmpty());
        QCOMPARE(stations->property("currentIndex").toInt(), 0);

        backend.toggleStationFavorite({{"name", "Second station"}, {"url_resolved", "https://example.invalid/second?part=1&other=2"},
                                       {"homepage", "https://example.invalid/website"}});
        QTRY_COMPARE(stations->property("count").toInt(), 2);
        stations->forceActiveFocus();
        auto *search = item(window->contentItem(), "stationSearch");
        QVERIFY(search);
        QTest::keyClick(window, Qt::Key_F6);
        QTRY_VERIFY(search->hasActiveFocus());
        for (auto key : {Qt::Key_S, Qt::Key_E, Qt::Key_C, Qt::Key_O, Qt::Key_N, Qt::Key_D}) QTest::keyClick(window, key);
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QCOMPARE(search->property("selectedText").toString(), search->property("text").toString());
        QCOMPARE(search->property("selectionColor").value<QColor>(), QColor(!theme.light() ? "#584361" : "#d9c6eb"));
        QCOMPARE(search->property("selectedTextColor").value<QColor>(), QColor(!theme.light() ? "#efe6dc" : "#292334"));
        QTest::keyClick(window, Qt::Key_Right);
        QTRY_COMPARE(stations->property("count").toInt(), 1);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(stations->hasActiveFocus());
        QCOMPARE(search->property("text").toString(), QString());
        QTRY_COMPARE(stations->property("count").toInt(), 2);
        QTest::keyClick(window, Qt::Key_F6, Qt::ShiftModifier);
        QTRY_VERIFY(item(window->contentItem(), "playButton")->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_F6);
        QTRY_VERIFY(stations->hasActiveFocus());
        stations->setProperty("currentIndex", 0);
        auto *firstRow = stations->property("currentItem").value<QQuickItem *>();
        QVERIFY(firstRow);
        auto *firstPlay = item(firstRow, "stationPlay");
        QVERIFY(firstPlay);
        const auto hoverPosition = firstRow->mapToScene(QPointF(160, 20)).toPoint();
        QTest::mouseMove(window, hoverPosition);
        QTRY_VERIFY(firstPlay->isVisible());
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_COMPARE(stations->property("currentIndex").toInt(), 1);
        QTRY_VERIFY(!firstPlay->isVisible());
        auto *nextPlay = item(stations->property("currentItem").value<QQuickItem *>(), "stationPlay");
        QVERIFY(nextPlay);
        QVERIFY(nextPlay->isVisible());
        QTest::mouseMove(window, hoverPosition + QPoint(8, 0));
        QTRY_VERIFY(firstPlay->isVisible());
        QTest::keyClick(window, Qt::Key_Up);
        QTRY_COMPARE(stations->property("currentIndex").toInt(), 0);
        auto *sidebar = item(window->contentItem(), "infoSidebar");
        QVERIFY(sidebar);
        QVERIFY(!sidebar->isVisible());
        QTest::keyClick(window, Qt::Key_I, Qt::ControlModifier);
        QTRY_VERIFY(sidebar->isVisible());
        QVERIFY(backend.current().isEmpty());
        QDesktopServices::setUrlHandler("https", this, "captureUrl");
        const auto unsetHandler = qScopeGuard([] { QDesktopServices::unsetUrlHandler("https"); });
        auto *website = item(sidebar, "infoLink_website");
        auto *stream = item(sidebar, "infoLink_stream");
        QVERIFY(website && stream);
        QTRY_VERIFY(website->isVisible() && stream->isVisible());
        QTRY_VERIFY(sidebar->width() > 100 && sidebar->height() > 100);
        QTRY_VERIFY(website->width() > 0 && website->height() > 0);
        QSignalSpy websiteClicks(website, SIGNAL(clicked()));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          website->mapToScene(QPointF(website->width()/2, website->height()/2)).toPoint());
        QCOMPARE(websiteClicks.count(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(lastOpenedUrl, QUrl("https://example.invalid/website"), 1000);
        website->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Tab);
        QTRY_VERIFY(stream->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(lastOpenedUrl, QUrl("https://example.invalid/second?part=1&other=2"));
        lastOpenedUrl.clear();
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_COMPARE(lastOpenedUrl, QUrl("https://example.invalid/second?part=1&other=2"));
        QVERIFY(backend.current().isEmpty()); // Opening links must not start playback.
        const auto normalSize = window->size();
        window->resize(520, 320);
        QTRY_VERIFY(sidebar->width() <= 208);
        website->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Tab);
        QTRY_VERIFY(stream->hasActiveFocus());
        lastOpenedUrl.clear();
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(lastOpenedUrl, QUrl("https://example.invalid/second?part=1&other=2"));
        // Focused links remain in the visible sidebar even in a small window.
        QTRY_VERIFY(stream->mapToScene(QPointF(0,stream->height())).y()
                    <= sidebar->mapToScene(QPointF(0,sidebar->height())).y());
        window->resize(normalSize);
        // Hovering over another station must leave the displayed details alone.
        QTRY_VERIFY(stations->width() > 100);
        const auto secondPosition = stations->mapToScene(QPointF(160, 69)).toPoint();
        QTest::mouseMove(window, secondPosition);
        QTest::qWait(100);
        QCOMPARE(sidebar->property("entry").toMap().value("name").toString(), QString("Second station"));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, secondPosition);
        QTRY_COMPARE(sidebar->property("entry").toMap().value("name").toString(), QString("Test station"));
        QTest::mouseMove(window, stations->mapToScene(QPointF(160,20)).toPoint());
        QTest::qWait(100);
        QCOMPARE(sidebar->property("entry").toMap().value("name").toString(), QString("Test station"));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, stations->mapToScene(QPointF(160,20)).toPoint());
        QTRY_COMPARE(sidebar->property("entry").toMap().value("name").toString(), QString("Second station"));
        sidebar->setProperty("entry", QVariantMap{{"homepage", "file:///etc/passwd"}, {"url_resolved", "not a URL"}});
        QTRY_VERIFY(!item(sidebar, "infoLink_website")->isVisible());
        QTRY_VERIFY(!item(sidebar, "infoLink_stream")->isVisible());
        QTest::keyClick(window, Qt::Key_I, Qt::ControlModifier);
        QTRY_VERIFY(!sidebar->isVisible());

        // The cover picker must be usable without a mouse.
        QTest::keyClick(window, Qt::Key_E, Qt::ControlModifier);
        auto *coverDialog = window->findChild<QObject *>("coverDialog");
        QVERIFY(coverDialog);
        QTRY_VERIFY(coverDialog->property("opened").toBool());
        auto *keywords = item(window->contentItem(), "coverKeywords");
        auto *covers = item(window->contentItem(), "coverList");
        QVERIFY(keywords && covers);
        QTRY_VERIFY(keywords->hasActiveFocus());
        QTRY_COMPARE(backend.covers().size(), 6);
        QTest::keyClick(window, Qt::Key_Tab);
        QTRY_VERIFY(covers->hasActiveFocus());
        QCOMPARE(covers->property("currentIndex").toInt(), 0);
        QTest::keyClick(window, Qt::Key_Right);
        QTRY_COMPARE(covers->property("currentIndex").toInt(), 1);
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_COMPARE(covers->property("currentIndex").toInt(), 5);
        QTest::keyClick(window, Qt::Key_Up);
        QTRY_COMPARE(covers->property("currentIndex").toInt(), 1);
        QTest::keyClick(window, Qt::Key_Return);
        const auto coverStation = backend.stations().first().toMap();
        QTRY_COMPARE(backend.cover(coverStation), backend.covers().at(1).toString());
        QVERIFY(backend.current().isEmpty());
        QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
        QTRY_VERIFY(keywords->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_X);
        QCOMPARE(keywords->property("text").toString(), QString("x"));
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(covers->hasActiveFocus());
        QTRY_COMPARE(backend.covers().size(), 6);
        QTest::keyClick(window, Qt::Key_Tab);
        QTRY_VERIFY(!covers->hasActiveFocus() && !keywords->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!coverDialog->property("visible").toBool());
        backend.setCover(coverStation, {});
        stations->forceActiveFocus();

        // Use the deterministic local station list to exercise Discover's shortcut.
        const auto selected = backend.stations().first().toMap();
        QVERIFY(backend.isFavorite(selected));
        window->setProperty("mode", 1);
        QTest::keyClick(window, Qt::Key_B, Qt::ControlModifier);
        QTRY_VERIFY(!backend.isFavorite(selected));
        QVERIFY(backend.current().isEmpty());
        auto *genreButton = item(window->contentItem(), "genreBrowser");
        auto *genrePanel = item(window->contentItem(), "genrePanel");
        QVERIFY(genreButton && genrePanel);
        QVERIFY(!genrePanel->isVisible());
        genreButton->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(genrePanel->isVisible());
        auto *jazzGroup = item(window->contentItem(), "genreGroup1");
        QVERIFY(jazzGroup);
        jazzGroup->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_COMPARE(window->property("genreGroup").toInt(), 1);
        QVERIFY(item(window->contentItem(), "genreTag_jazz"));
        genreButton->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(!genrePanel->isVisible());
        stations->forceActiveFocus();
        window->setProperty("mode", 0);

        auto *help = window->findChild<QObject *>("help");
        QTest::keyClick(window, Qt::Key_F1);
        QTRY_VERIFY(help->property("opened").toBool());
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        auto *preferences = window->findChild<QObject *>("preferences");
        QVERIFY(preferences);
        QTest::keyClick(window, Qt::Key_Comma, Qt::ControlModifier);
        QTRY_VERIFY(preferences->property("opened").toBool());
        auto *dark = item(window->contentItem(), "theme_dark");
        auto *light = item(window->contentItem(), "theme_light");
        QVERIFY(dark && light);
        QVERIFY(dark->height() <= 30);
        dark->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_COMPARE(theme.mode(), QString("dark"));
        QTest::keyClick(window, Qt::Key_Backtab);
        // Keyboard navigation must move among the theme buttons.
        QTRY_VERIFY(light->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(theme.mode(), QString("light"));
        auto *up = item(window->contentItem(), "shortcut_moveUp");
        auto *down = item(window->contentItem(), "shortcut_moveDown");
        auto *last = item(window->contentItem(), "shortcut_select");
        QVERIFY(up && down && last);
        QVERIFY(up->height() <= 28);
        auto *filter = item(window->contentItem(), "shortcutSearch");
        auto *german = item(window->contentItem(), "language_de");
        QVERIFY(filter && german);
        QVERIFY(filter->height() <= 28);
        QVERIFY(german->height() <= 30);
        filter->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_M);
        QTRY_COMPARE(filter->property("text").toString(), QString("m"));
        filter->setProperty("text", "move favorite");
        QTRY_VERIFY(up->isVisible() && down->isVisible());
        QVERIFY(!last->isVisible());
        filter->setProperty("text", "Return");
        QTRY_VERIFY(last->isVisible());
        QVERIFY(!up->isVisible());
        filter->setProperty("text", "no_matching_shortcut");
        QTRY_VERIFY(item(window->contentItem(), "noShortcutResults")->isVisible());
        filter->setProperty("text", "");
        german->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(translator.mode(), QString("de"));
        QTRY_COMPARE(item(window->contentItem(), "shortcutSearch")->property("placeholderText").toString(), QString("Tastenkürzel suchen"));
        filter = item(window->contentItem(), "shortcutSearch");
        filter->setProperty("text", "Favorit nach oben");
        QTRY_VERIFY(item(window->contentItem(), "shortcut_moveUp")->isVisible());
        QVERIFY(!item(window->contentItem(), "shortcut_select")->isVisible());
        filter->setProperty("text", "");
        auto *english = item(window->contentItem(), "language_en");
        english->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(translator.mode(), QString("en"));
        QTRY_COMPARE(item(window->contentItem(), "shortcutSearch")->property("placeholderText").toString(), QString("Search shortcuts"));
        // Retranslation can recreate delegates: reacquire them.
        up = item(window->contentItem(), "shortcut_moveUp");
        down = item(window->contentItem(), "shortcut_moveDown");
        last = item(window->contentItem(), "shortcut_select");
        QVERIFY(up && down && last);

        const auto original = up->property("text").toString();
        filter = item(window->contentItem(), "shortcutSearch");
        filter->setProperty("text", "move favorite");
        QTRY_VERIFY(up->isVisible());
        auto *error = item(window->contentItem(), "shortcutError");
        QVERIFY(error);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          up->mapToScene(QPointF(up->width()/2, up->height()/2)).toPoint());
        QTRY_VERIFY(up->property("recording").toBool());
        QTest::keyPress(window, Qt::Key_Control);
        QVERIFY(up->property("recording").toBool());
        QTest::keyRelease(window, Qt::Key_Control);
        QTest::keyClick(window, Qt::Key_Down, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_VERIFY(error->isVisible());
        QVERIFY(error->property("text").toString().contains("Move favorite down"));
        QCOMPARE(up->property("text").toString(), original);
        // Detect the fixed station information shortcut too.
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(up->property("recording").toBool());
        QTest::keyClick(window, Qt::Key_I, Qt::ControlModifier);
        QTRY_VERIFY(error->property("text").toString().contains("Station information"));
        QCOMPARE(up->property("text").toString(), original);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(up->property("recording").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!up->property("recording").toBool());
        QVERIFY(preferences->property("opened").toBool());
        QCOMPARE(up->property("text").toString(), original);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(up->property("recording").toBool());
        QTest::keyClick(window, Qt::Key_F8);
        QTRY_COMPARE(up->property("text").toString(), QString("F8"));
        QVERIFY(!error->isVisible());
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(up->property("recording").toBool());
        QTest::keyClick(window, Qt::Key_Up, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_COMPARE(up->property("text").toString(), original);
        filter->setProperty("text", "");
        last->forceActiveFocus();
        QTRY_VERIFY(last->hasActiveFocus());
        auto *scroll = item(window->contentItem(), "shortcutScroll");
        QVERIFY(scroll);
        auto *viewport = scroll->property("contentItem").value<QQuickItem *>();
        QVERIFY(viewport);
        QTRY_VERIFY(viewport->property("contentY").toReal() > 0);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!preferences->property("visible").toBool());

        // Change a shortcut, then use it outside preferences and restore it.
        QTest::keyClick(window, Qt::Key_Comma, Qt::ControlModifier);
        QTRY_VERIFY(preferences->property("opened").toBool());
        filter->setProperty("text", "Shortcuts");
        auto *helpKey = item(window->contentItem(), "shortcut_help");
        QVERIFY(helpKey && helpKey->isVisible());
        const auto originalHelp = helpKey->property("text").toString();
        helpKey->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(helpKey->property("recording").toBool());
        QTest::keyClick(window, Qt::Key_Q, Qt::ControlModifier);
        QTRY_VERIFY(error->property("text").toString().contains("Quit"));
        QCOMPARE(helpKey->property("text").toString(), originalHelp);
        QTest::keyClick(window, Qt::Key_Return);
        QTest::keyClick(window, Qt::Key_F9);
        QTRY_COMPARE(helpKey->property("text").toString(), QString("F9"));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!preferences->property("visible").toBool());
        QTest::keyClick(window, Qt::Key_F9);
        QTRY_VERIFY(help->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());
        QTest::keyClick(window, Qt::Key_Comma, Qt::ControlModifier);
        QTRY_VERIFY(preferences->property("opened").toBool());
        filter->setProperty("text", "Shortcuts");
        helpKey->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
        QTest::keyClick(window, Qt::Key_F1);
        QTRY_COMPARE(helpKey->property("text").toString(), originalHelp);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!preferences->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(radioQTests)
#include "radioq_tests.moc"
