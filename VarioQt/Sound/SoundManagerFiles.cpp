#include "SoundManagerFiles.h"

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

QStringList SoundManagerFiles::fileExtensions()
{
    return QStringList("*.txt");
}
