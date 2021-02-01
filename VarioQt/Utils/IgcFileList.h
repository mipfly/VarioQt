#ifndef IGCFILELIST_H
#define IGCFILELIST_H

#include "FileList.h"

class IgcFileList : public FileList
{
public:
    IgcFileList(QString basePath);

protected:
    QStringList fileExtensions()Q_DECL_OVERRIDE;
};

#endif // IGCFILELIST_H
