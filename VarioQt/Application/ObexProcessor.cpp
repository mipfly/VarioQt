#include "ObexProcessor.h"
#include "Utils/FileUtils.h"
#include "Application/VarioQSettings.h"
#include "ApplicationManager.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDebug>

/* Where obexd puts what a phone sends. The image's S81btservices starts it
   with -r /mnt/mipfly/obex; the second entry is the root older scripts used,
   kept so a unit with an old init script still has its files picked up. */
const QStringList ObexProcessor::inboxes = {
    "/mnt/mipfly/obex",
    "/mnt/mipfly/temp/bluetooth"
};

ObexProcessor::ObexProcessor()
{
    // No clean-up of the inbox here: a file sent while the instrument was
    // booting, or before an update restarted the app, is still worth sorting.
    // Anything half-written is skipped by processFiles until it is complete.
    connect(&mProcessTimer,&QTimer::timeout,this,&ObexProcessor::processFiles);
#ifndef VARIOQT_DESKTOP
    mProcessTimer.start(5000);
#endif
}

void ObexProcessor::processFiles()
{
#ifdef VARIOQT_DESKTOP
    return;
#else
    for (const QString &inbox : inboxes) {
        QDir dir(inbox);
        if (!dir.exists())
            continue;

        const QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
        for (const QFileInfo &fi : files) {
            // obexd still has the file open while the transfer is running.
            if (FileUtils::inUse(fi.absoluteFilePath())) {
                qDebug() << "ObexProcessor:" << fi.fileName() << "still downloading";
                continue;
            }
            processFile(fi);
        }
    }
#endif
}

void ObexProcessor::processFile(const QFileInfo &fi)
{
    const QString ext = fi.suffix().toLower();
    QString destDir;
    QString message;

    if (ext == "mbtiles") {
        destDir = "/mnt/mipfly/maps";
        message = tr("Map received");
    } else if (ext == "txt") {
        destDir = "/mnt/mipfly/airspace";
        message = tr("Airspace received");
    } else if (ext == "wpt") {
        destDir = "/mnt/mipfly/waypointFiles";
        message = tr("Waypoints received");
    } else if (ext == "xctsk") {
        destDir = "/mnt/mipfly/taskFiles";
        message = tr("*.xctsk received");
    } else if (ext == "qm") {
        destDir = "/mnt/mipfly/languages";
        message = tr("*.qm received");
    }

    if (destDir.isEmpty()) {
        // The inbox is not storage: an unsupported file would otherwise sit
        // there for ever, being re-examined every five seconds.
        qDebug() << "ObexProcessor: discarding unsupported file" << fi.fileName();
        QFile::remove(fi.absoluteFilePath());
        emit fileReceivedMsg(tr("Unsupported file"));
        return;
    }

    if (!moveTo(fi, destDir)) {
        emit fileReceivedMsg(tr("File move failed"));
        return;
    }
    emit fileReceivedMsg(message);

    if (ext == "qm") {
        VarioQSettings settings;
        QString language = settings.value("language","english.qm").toString();
        ApplicationManager::instance().translator.load("languages/"+language);
    }
}

bool ObexProcessor::moveTo(const QFileInfo &fi, const QString &destDir)
{
#ifdef VARIOQT_DESKTOP
    Q_UNUSED(fi);
    Q_UNUSED(destDir);
    return false;
#else
    QDir().mkpath(destDir);
    const QString target = destDir + "/" + fi.fileName();

    // Sending the same file again replaces the previous copy, as mv did.
    if (QFile::exists(target) && !QFile::remove(target)) {
        qWarning() << "ObexProcessor: cannot replace" << target;
        return false;
    }
    if (!QFile::rename(fi.absoluteFilePath(), target)) {
        qWarning() << "ObexProcessor: cannot move" << fi.absoluteFilePath() << "to" << target;
        return false;
    }
    // A file the phone wrote is 0600; other readers (mass storage over USB,
    // the logger) expect the data partition's usual world-readable files.
    QFile::setPermissions(target, QFile::ReadOwner | QFile::WriteOwner |
                                  QFile::ReadGroup | QFile::WriteGroup |
                                  QFile::ReadOther | QFile::WriteOther);
    qDebug() << "ObexProcessor:" << fi.fileName() << "->" << destDir;
    return true;
#endif
}
