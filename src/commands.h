#pragma once
#include <QJsonObject>
#include <QLocalServer>
#include <QStringList>
class Backend;

// One local owner coordinates GUI and CLI. Result envelopes also work offline.
QJsonObject executeCommand(Backend &backend, const QStringList &args);
QJsonObject commandError(int code, const QString &message);
class CommandServer : public QLocalServer {
public:
    explicit CommandServer(Backend &backend, QObject *parent = nullptr);
    bool start();
};
QJsonObject requestOwner(const QStringList &args, bool &connected);
