#include "RawWebReplay.h"

RawWebReplay::RawWebReplay(QString logPath)
{
    mLogFile.setFileName(logPath);
    mLogFile.open(QIODevice::ReadOnly);

    connect(&mStepTimer,SIGNAL(timeout()),this,SLOT(tick()));
    mStepTimer.start(100);
}

RawWebReplay::~RawWebReplay()
{
    mLogFile.close();
}

void RawWebReplay::tick()
{
    if(!mLogFile.atEnd())
    {
        QString line;
        do
        {
            line = mLogFile.readLine();
            emit logLine(line);
        }
        while (!line.startsWith("$GVAR"));
    }
}
