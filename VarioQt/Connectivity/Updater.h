#ifndef UPDATER_H
#define UPDATER_H

#include <QObject>
#include <QString>
#include "QFuture"
#include <QtCore>
#include <QtConcurrent/QtConcurrent>

class Updater : public QObject
{
    Q_OBJECT
public:
    //const QString
    Updater();
    void checkConnection();
    void grabUpdateFiles();
    void grabUiUpdateFiles();
    void grabMixerUpdateFiles();
    void grabOsUpdateFiles();
    void deploy();
    void deployOs();
    void deployUi();
    void deployMixer();

    void setUserId(const QString &value);
    void setUserKey(const QString &value);
    bool getUpdateToBeta() const;
    void setUpdateToBeta(bool value);

signals:
    void connectionStatusResult(bool connected);
    void grabUpdateResult(bool connected);

private:
    bool updateToBeta = false;
    QFuture<bool> internetExistsFuture;
    QFutureWatcher<bool> internetExistsWtcher;

    QFuture<void> grabUpdateFuture;
    QFutureWatcher<void> grabUpdateWatcher;

    QString userId;
    QString userKey;

private slots:
    void internetExistsFinished();
    void grabUpdateFinished();

};
#endif // UPDATER_H
