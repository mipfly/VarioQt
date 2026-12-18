#ifndef OSUPDATEMANAGER_H
#define OSUPDATEMANAGER_H

#include <QFutureWatcher>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QTimer>

#include "Connectivity/NetStats.h"

/* System (OS) updates of the OneX card, published next to the VarioQt update
   but versioned on their own.

   The card's system version is /root/version.txt (Version::OSVersion); cards
   from before it existed report V1.0.0. The update folder holds index.txt,
   one line per published step:

       from=V1.0.0 to=V2.0.0-RO file=os-V1.0.0-V2.0.0-RO.tar size=12345 sha256=<hex>

   (key=value, any order, '#' comments). A card applies the step whose "from"
   is its own version, reboots, and on the next check takes the step from the
   version it reached, so updates chain across versions (and a direct step
   can be published as well; the first matching line wins).

   A package is a tar with install.sh at its root; install.sh does the work
   for that one step, logs to /mnt/mipfly/osupdate.log and writes the new
   /root/version.txt last. The package is looked for first in
   /mnt/mipfly/osupdate/ (index.txt and package copied there over USB, for
   cards without internet), then online under OsUpdate/BaseUrl (default
   <NetUtils::host>downloads/osUpdatesOneX/).

   Bench hook: /tmp/osupdate.cmd containing "check" or "install" (install
   without asking) is acted on and removed within 2 s. */
class OsUpdateManager : public QObject
{
    Q_OBJECT
public:
    static OsUpdateManager &instance();

    struct Step {
        QString from, to, file, sha256;
        qint64 size = -1;
        bool local = false;     // found in /mnt/mipfly/osupdate
        bool valid() const { return !from.isEmpty() && !to.isEmpty() && !file.isEmpty(); }
    };
    static QList<Step> parseIndex(const QString &text);
    static Step stepFor(const QList<Step> &steps, const QString &version);
    static QString currentVersion();
    static QString localDir();
    static QString logPath();

    QString baseUrl() const;
    bool busy() const { return mBusy; }
    Step pending() const { return mPending; }

    /* Looks for a step from this card's version. userRequested: report "up to
       date" and errors too (the background check stays quiet). */
    void check(bool userRequested);
    // Installs the step found by the last check.
    void install();

signals:
    void stepAvailable(const QString &from, const QString &to);
    void newMessage(const QString &caption, const QString &msg);
    void installed(const QString &to);   // reboot to start the new system

private slots:
    void statusChanged(NetStats::connectionStatus status);
    void pollCommandFile();
    void installFinished();

private:
    explicit OsUpdateManager(QObject *parent = nullptr);
    void foundIndex(const QString &text, bool local, bool userRequested);
    static void log(const QString &line);
    static QString runInstall(Step step, QString baseUrl);

    QNetworkAccessManager *mNet = nullptr;
    QTimer mCommandTimer;
    QTimer mProgressTimer;
    int mProgress = 0;
    bool mFirstNetAccess = true;
    bool mBusy = false;
    bool mAutoInstall = false;
    Step mPending;
    QFutureWatcher<QString> mWatcher;
};

#endif // OSUPDATEMANAGER_H
