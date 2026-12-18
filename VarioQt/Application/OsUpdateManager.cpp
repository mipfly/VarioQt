#include "OsUpdateManager.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QtConcurrent/QtConcurrent>
#include <sys/wait.h>

#include "Application/VarioQSettings.h"
#include "Application/Version.h"
#include "Connectivity/NetStatsManager.h"
#include "Connectivity/NetUtils.h"
#include "Utils/PowerOffManager.h"

namespace {
const char *const CommandFile = "/tmp/osupdate.cmd";
const char *const WorkDir = "/mnt/mipfly/temp/osupdate";

int shell(const QString &cmd)
{
    const int rc = system(cmd.toLocal8Bit().constData());
    return (rc != -1 && WIFEXITED(rc)) ? WEXITSTATUS(rc) : -1;
}

QString sha256Of(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QString();
    QCryptographicHash h(QCryptographicHash::Sha256);
    if (!h.addData(&f))
        return QString();
    return QString::fromLatin1(h.result().toHex());
}
} // namespace

OsUpdateManager &OsUpdateManager::instance()
{
    static OsUpdateManager manager;
    return manager;
}

OsUpdateManager::OsUpdateManager(QObject *parent) : QObject(parent)
{
    mNet = new QNetworkAccessManager(this);
    connect(&NetStatsManager::instance().netStats, &NetStats::statusChanged,
            this, &OsUpdateManager::statusChanged);
    connect(&mWatcher, &QFutureWatcher<QString>::finished, this, &OsUpdateManager::installFinished);

    connect(&mCommandTimer, &QTimer::timeout, this, &OsUpdateManager::pollCommandFile);
    mCommandTimer.start(2000);

    mProgressTimer.setInterval(1000);
    connect(&mProgressTimer, &QTimer::timeout, this, [this] {
        static const char *const dots[] = {".", "..", "..."};
        emit newMessage(tr("System update"), tr("Installing") + dots[mProgress++ % 3]);
    });

    // A package copied onto the card over USB needs no network: look once
    // after start-up, once the UI is up.
    QTimer::singleShot(45000, this, [this] { check(false); });
}

QString OsUpdateManager::currentVersion()
{
    const QString v = Version::OSVersion().trimmed();
    return v.isEmpty() ? QStringLiteral("V1.0.0") : v;
}

QString OsUpdateManager::localDir() { return QStringLiteral("/mnt/mipfly/osupdate"); }
QString OsUpdateManager::logPath() { return QStringLiteral("/mnt/mipfly/osupdate.log"); }

QString OsUpdateManager::baseUrl() const
{
    QString url = VarioQSettings().value("OsUpdate/BaseUrl",
                                         NetUtils::host + "downloads/osUpdatesOneX/").toString();
    if (!url.endsWith('/'))
        url += '/';
    return url;
}

void OsUpdateManager::log(const QString &line)
{
    QFile f(logPath());
    if (f.open(QIODevice::Append | QIODevice::Text))
        f.write((QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss ")
                 + "[VarioQt] " + line + "\n").toUtf8());
}

QList<OsUpdateManager::Step> OsUpdateManager::parseIndex(const QString &text)
{
    QList<Step> steps;
    for (QString line : text.split('\n')) {
        const int hash = line.indexOf('#');
        if (hash >= 0) line.truncate(hash);
        line = line.trimmed();
        if (line.isEmpty()) continue;
        Step s;
        for (const QString &field : line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts)) {
            const int eq = field.indexOf('=');
            if (eq <= 0) continue;
            const QString key = field.left(eq), value = field.mid(eq + 1);
            if (key == "from") s.from = value;
            else if (key == "to") s.to = value;
            else if (key == "file") s.file = value;
            else if (key == "sha256") s.sha256 = value.toLower();
            else if (key == "size") s.size = value.toLongLong();
        }
        // A file name only: no paths, so a package can never be written or
        // read outside the update folders.
        if (s.valid() && !s.file.contains('/') && !s.file.startsWith('.'))
            steps.append(s);
    }
    return steps;
}

OsUpdateManager::Step OsUpdateManager::stepFor(const QList<Step> &steps, const QString &version)
{
    for (const Step &s : steps)
        if (s.from == version && s.to != version)
            return s;
    return Step();
}

void OsUpdateManager::statusChanged(NetStats::connectionStatus status)
{
    if (status == NetStats::InternetConnected && mFirstNetAccess) {
        mFirstNetAccess = false;
        // After the VarioQt update check (20 s), so the two prompts do not collide.
        QTimer::singleShot(60000, this, [this] { check(false); });
    }
}

void OsUpdateManager::check(bool userRequested)
{
    if (mBusy) return;
    QFile local(localDir() + "/index.txt");
    if (local.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QString text = QString::fromUtf8(local.readAll());
        if (stepFor(parseIndex(text), currentVersion()).valid()) {
            foundIndex(text, true, userRequested);
            return;
        }
    }
#ifdef VARIOQT_DESKTOP
    if (userRequested) emit newMessage(tr("System update"), tr("Unavailable on desktop"));
#else
    if (NetStatsManager::instance().netStats.stats() != NetStats::InternetConnected) {
        if (userRequested) emit newMessage(tr("System update"), tr("No internet"));
        mAutoInstall = false;
        return;
    }
    QNetworkReply *reply = mNet->get(QNetworkRequest(QUrl(baseUrl() + "index.txt")));
    connect(reply, &QNetworkReply::finished, this, [this, reply, userRequested] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            qDebug() << "OsUpdate: index failed:" << reply->errorString();
            if (userRequested) emit newMessage(tr("System update"), tr("No connection"));
            mAutoInstall = false;
            return;
        }
        foundIndex(QString::fromUtf8(reply->readAll()), false, userRequested);
    });
#endif
}

void OsUpdateManager::foundIndex(const QString &text, bool local, bool userRequested)
{
    Step step = stepFor(parseIndex(text), currentVersion());
    if (!step.valid()) {
        if (userRequested)
            emit newMessage(tr("System"), tr("Up to date") + " " + currentVersion());
        mAutoInstall = false;
        return;
    }
    step.local = local;
    mPending = step;
    qDebug() << "OsUpdate: step" << step.from << "->" << step.to << (local ? "(card)" : "(online)");
    if (mAutoInstall) {
        mAutoInstall = false;
        install();
        return;
    }
    emit stepAvailable(step.from, step.to);
}

void OsUpdateManager::install()
{
    if (mBusy || !mPending.valid()) return;
    if (!PowerOffManager::instance().canRequest()) {
        emit newMessage(tr("System update"), tr("Flying or exiting"));
        return;
    }
    mBusy = true;
    mProgress = 0;
    mProgressTimer.start();
    log(QString("installing %1 -> %2 (%3, %4)").arg(mPending.from, mPending.to, mPending.file,
                                                    mPending.local ? "from the card" : baseUrl()));
    mWatcher.setFuture(QtConcurrent::run(&OsUpdateManager::runInstall, mPending, baseUrl()));
}

/* Worker thread: fetch, verify, unpack and run the step's installer. Returns
   an empty string on success, else the reason. */
QString OsUpdateManager::runInstall(Step step, QString baseUrl)
{
    QDir().mkpath(WorkDir);
    QString package;
    if (step.local) {
        package = localDir() + "/" + step.file;
    } else {
        package = QString(WorkDir) + "/" + step.file;
        QFile::remove(package);
        NetUtils::wget(baseUrl + step.file, WorkDir);
    }
    const QFileInfo info(package);
    if (!info.exists())
        return tr("Download failed");
    if (step.size >= 0 && info.size() != step.size)
        return tr("Wrong size");
    if (!step.sha256.isEmpty() && sha256Of(package) != step.sha256)
        return tr("Bad checksum");

    const QString unpack = QString(WorkDir) + "/pkg";
    shell(QString("rm -rf '%1'").arg(unpack));
    QDir().mkpath(unpack);
    if (shell(QString("tar xf '%1' -C '%2'").arg(package, unpack)) != 0)
        return tr("Bad package");
    if (!QFile::exists(unpack + "/install.sh"))
        return tr("Bad package");

    const int rc = shell(QString("sh '%1/install.sh' >> '%2' 2>&1").arg(unpack, logPath()));
    if (rc != 0)
        return tr("Install failed") + QString(" (%1)").arg(rc);
    if (currentVersion() != step.to)
        return tr("Version not updated");

    shell(QString("rm -rf '%1'").arg(unpack));
    if (!step.local)
        QFile::remove(package);
    return QString();
}

void OsUpdateManager::installFinished()
{
    mProgressTimer.stop();
    mBusy = false;
    const QString error = mWatcher.result();
    if (!error.isEmpty()) {
        log("failed: " + error);
        emit newMessage(tr("System update"), error);
        return;
    }
    log("installed " + mPending.to + "; rebooting");
    const QString to = mPending.to;
    mPending = Step();
    emit installed(to);
}

void OsUpdateManager::pollCommandFile()
{
    QFile cmd(CommandFile);
    if (!cmd.exists() || !cmd.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    const QString what = QString::fromLatin1(cmd.readAll()).trimmed();
    cmd.close();
    cmd.remove();
    if (what == "check") {
        check(true);
    } else if (what == "install") {
        mAutoInstall = true;
        check(true);
    }
}
