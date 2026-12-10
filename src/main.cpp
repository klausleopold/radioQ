// radioq — one line on what it does.

#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>
#include <QLockFile>
#include <QTextStream>
#include "profile.h"
#include "commands.h"

#include "backend.h"
#ifdef Q_OS_LINUX
#include "mpris.h"
#endif
#include "cli.h"
#include "theme.h"
#include "translator.h"
#include "shortcutkeys.h"

int main(int argc, char *argv[]) {
    QStringList args;
    for (int i = 0; i < argc; ++i) args.append(QString::fromLocal8Bit(argv[i]));
    QString error;
    if (!configureProfile(args,error)) { QTextStream(stderr) << error << Qt::endl; return 2; }
    const bool cli = args.size() > 1 && args.value(1) != "open";
    if (cli) qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    app.setOrganizationName("radioQ");
    app.setOrganizationDomain("radioq.local");
    app.setApplicationName("radioq");
    app.setApplicationVersion("1.2.1");
    if (cli) return runCli(args);
    QLockFile ownerLock(ownerLockPath());
    if (!ownerLock.tryLock(0)) { QTextStream(stderr) << "radioQ profile already in use" << Qt::endl; return 4; }

    // Matches the window to radioq.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("radioq");
    app.setWindowIcon(QIcon::fromTheme("radioq", QIcon(":/radioq.svg")));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the UI language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Backend backend;
    QObject::connect(&translator, &Translator::changed, &backend, &Backend::refreshCountries);
    CommandServer commands(backend);
    if (!commands.start()) { QTextStream(stderr) << "Cannot start local player control" << Qt::endl; return 4; }

    ShortcutKeys shortcutKeys;
    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.rootContext()->setContextProperty("shortcutKeys", &shortcutKeys);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

#ifdef Q_OS_LINUX
    std::unique_ptr<Mpris> mpris;
    if (!isolatedProfile()) mpris = std::make_unique<Mpris>(backend);
    if (mpris) QObject::connect(mpris.get(), &Mpris::quitRequested, &app, &QCoreApplication::quit);
    if (mpris) QObject::connect(mpris.get(), &Mpris::raiseRequested, &engine, [&engine] {
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst())) {
            window->show();
            window->raise();
            window->requestActivate();
        }
    });

#endif

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
