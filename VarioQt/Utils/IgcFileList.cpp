#include "IgcFileList.h"

IgcFileList::IgcFileList(QString basePath) : FileList(basePath)
{

}

QStringList IgcFileList::fileExtensions()
{
    return QStringList("*igc");
}
