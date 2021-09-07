#include <QtDebug>

#include <QString>
#include "LocalReplay.h"
#include "Hardware/HardwareManager.h"


LocalReplay::LocalReplay(QString filename)
{
    rawFile.setFileName(filename);
    HardwareManager::instance().gpsServ.setActive(false);
    HardwareManager::instance().varioServ.setActive(false);
    if(rawFile.open(QIODevice::ReadOnly))
    {
        qDebug()<<"Raw file opened succesfully!";

        while(!rawFile.atEnd())
        {
            lines.append(rawFile.readLine());
        }

        replayTimer.start(100);
    }
}

LocalReplay::~LocalReplay()
{
    rawFile.close();
}

void LocalReplay::run()
{
    while(!done)
    {
        if(++linePos<lines.count())
        {
            HardwareManager::instance().varioServ.pushFakeData(lines[linePos]);
            if(lines[linePos][2]=='V')QThread::msleep(100);
        }
    }
}
