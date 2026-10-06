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
    static QStringList fileNamePatterns();

    // Lays the standard mixers into soundm/ if they are not already there.
    // Safe to call on every start; it never overwrites an existing file.
    static void deployStandardMixers();

private:
    QStringList fileExtensions() override;
};

#endif // SOUNDMANAGERFILES_H
