#pragma once
#include <QString>
#include <QStringList>

// Resolve before constructing any Qt settings or desktop objects.
bool configureProfile(QStringList &args, QString &error);
QString ownerEndpoint();
QString ownerLockPath();
bool isolatedProfile();
