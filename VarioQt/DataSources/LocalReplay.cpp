#include <QtDebug>

#include <QString>
#include "LocalReplay.h"
#include "Hardware/HardwareManager.h"


LocalReplay::LocalReplay(QString filename, QObject *parent) : QObject(parent)
{
    rawFile.setFileName(filename);
    if(rawFile.open(QIODevice::ReadOnly))
    {
        qDebug()<<"Raw file opened succesfully!";
        lastLine = rawFile.readLine();
        connect(&replayTimer,&QTimer::timeout,this,&LocalReplay::timeout);
        replayTimer.start(100);
    }
}

LocalReplay::~LocalReplay()
{
    rawFile.close();
}

void LocalReplay::timeout()
{
    while (!rawFile.atEnd()) {
        HardwareManager::instance().gpsServ.pushFakeData(lastLine);
        lastLine = rawFile.readLine();
        if(lastLine[2]=='V')break;
    }
}
