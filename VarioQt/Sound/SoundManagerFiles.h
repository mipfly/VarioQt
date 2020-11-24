#ifndef SOUNDMANAGERFILES_H
#define SOUNDMANAGERFILES_H

#include <QString>
#include <QStringList>

#include "Utils/FileList.h"

class SoundManagerFiles : public FileList
{
public:
    SoundManagerFiles();

    static QString basePath();
    static QString fileToFullPath(QString filename);
    static QString defaultFile();

private:
    QStringList fileExtensions() override;
};

#endif // SOUNDMANAGERFILES_H
