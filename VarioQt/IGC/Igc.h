#ifndef IGC_H
#define IGC_H

#include <QFile>

#include "Utils/FileList.h"

class Igc
{
    FileList mIgcFiles;
    QStringList mIgcFileNames;
    bool mUseStdandardIgcName = false;
    QString mLocationName = "NO-LOCATION";
    QFile mIgcFileHandler;
public:
    Igc();
    void setUseStdandardIgcName(bool useStdandardIgcName);
    void setLocationName(const QString &locationName);
    QString createNewFile(float hdop);
    void closeFile();
    void writeLine(QString line);
private:
    QString nameNext();
};

#endif // IGC_H
