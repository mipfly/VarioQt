#include "UiFileList.h"

UiFileList::UiFileList(QString basePath) : FileList(basePath)
{

}

QStringList UiFileList::fileExtensions()
{
    return QStringList("*.xml");
}
