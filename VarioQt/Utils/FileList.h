#ifndef FILELIST_H
#define FILELIST_H

#include <QStringList>
#include <QString>

class FileList
{
public:
    FileList(QString basePath);
    QStringList files(bool returnExtension = true);

protected:
    QString mBasePath;
    virtual QStringList fileExtensions();
};

#endif // FILELIST_H
