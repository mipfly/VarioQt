#include "SoundManagerFiles.h"

#include <QDir>
#include <QFile>
#include <QDebug>

SoundManagerFiles::SoundManagerFiles() : FileList(basePath())
{

}

QString SoundManagerFiles::basePath()
{
    return QString("soundm");
}

QString SoundManagerFiles::fileToFullPath(QString filename)
{
    return basePath()+"/"+filename;
}

QString SoundManagerFiles::defaultFile()
{
    return QString("default.txt");
}

QStringList SoundManagerFiles::fileNamePatterns()
{
    return QStringList("*.txt");
}

QStringList SoundManagerFiles::fileExtensions()
{
    return fileNamePatterns();
}

void SoundManagerFiles::deployStandardMixers()
{
    // Without a mixer VarioSound never builds its frequency table, so the WAV
    // alerts still play but the vario itself is mute. Mixers otherwise only
    // arrive per account over the network, which leaves a fresh instrument --
    // and any instrument used offline -- silent on its main function. The
    // standard set is compiled in and laid down here instead.
    //
    // Existing files are never overwritten: a pilot who has edited a mixer of
    // the same name keeps their version.
    QDir dir;
    if(!dir.exists(basePath()) && !dir.mkpath(basePath()))
    {
        qWarning() << "Could not create" << basePath() << "- the vario will be mute";
        return;
    }

    const QString stock(":/rescpy/soundm/");
    for(const QString &name : QDir(stock).entryList(fileNamePatterns(), QDir::Files))
    {
        const QString target = fileToFullPath(name);
        if(QFile::exists(target))continue;
        if(QFile::copy(stock + name, target))
        {
            // Resources are read-only and QFile::copy carries that across.
            QFile::setPermissions(target, QFile::ReadOwner  | QFile::WriteOwner |
                                          QFile::ReadGroup  | QFile::ReadOther);
            qDebug() << "Deployed standard mixer" << name;
        }
        else
            qWarning() << "Could not deploy standard mixer" << name;
    }
}
