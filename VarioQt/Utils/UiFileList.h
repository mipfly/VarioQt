#ifndef UIFILELIST_H
#define UIFILELIST_H

#include "FileList.h"

class UiFileList : public FileList
{
public:
    UiFileList(QString basePath);

protected:
    QStringList fileExtensions() override;
};

#endif // UIFILELIST_H
