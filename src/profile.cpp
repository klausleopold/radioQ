#include "profile.h"
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QCryptographicHash>
#include <QFile>

namespace { QString profileRoot; }

bool configureProfile(QStringList &args, QString &error) {
    const auto index = args.indexOf("--profile");
    if (index < 0) return true;
    if (index + 1 >= args.size() || !QDir::isAbsolutePath(args[index + 1])) {
        error = "--profile requires an absolute directory"; return false;
    }
    profileRoot = QDir::cleanPath(args[index + 1]);
    args.removeAt(index + 1); args.removeAt(index);
    if (args.contains("--profile")) { error = "Duplicate --profile"; return false; }
    for (const QString sub : {"config", "data", "cache"}) {
        if (!QDir().mkpath(profileRoot + "/" + sub)) { error = "Cannot create profile directory"; return false; }
    }
    // Qt and all QSettings consumers share the same isolated user scope.
    qputenv("XDG_CONFIG_HOME", (profileRoot + "/config").toUtf8());
    qputenv("XDG_DATA_HOME", (profileRoot + "/data").toUtf8());
    qputenv("XDG_CACHE_HOME", (profileRoot + "/cache").toUtf8());
    qunsetenv("HYPRLAND_INSTANCE_SIGNATURE");
    qunsetenv("OMARCHY_PATH");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, profileRoot + "/config");
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, profileRoot + "/config");
    return true;
}

bool isolatedProfile() { return !profileRoot.isEmpty(); }

QString ownerLockPath() {
    const QString path = QFileInfo(QSettings("radioQ", "radioQ").fileName()).absolutePath();
    QDir().mkpath(path);
    return path + "/radioq.owner.lock";
}

QString ownerEndpoint() {
    const auto hash = QCryptographicHash::hash(ownerLockPath().toUtf8(), QCryptographicHash::Sha256).toHex().left(24);
    const auto runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    return runtime + "/radioq-" + QString::fromLatin1(hash) + ".sock";
}
