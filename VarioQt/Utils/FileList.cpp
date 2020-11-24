#include "FileList.h"
#include <QDir>

FileList::FileList(QString basePath)
{
    mBasePath = basePath;
}

QStringList FileList::files(bool returnExtension)
{
    QDir directory(mBasePath);
    QStringList fileFilter = fileExtensions();
    QStringList files;
    if(fileFilter.count()==0)
    {
        files = directory.entryList(QDir::Files,QDir::SortFlag::Name);
    }
    else
    {
        files = directory.entryList(fileFilter,QDir::Files,QDir::SortFlag::Name);
    }
    if(returnExtension == false)
    {
        for(int i=0;i<files.count();i++)
        {
            files[i] = files.at(i).left(files.at(i).lastIndexOf("."));
        }
    }
    return files;
}

QStringList FileList::fileExtensions()
{
    return QStringList();
}
