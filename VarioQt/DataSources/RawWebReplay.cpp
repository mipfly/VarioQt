#include "RawWebReplay.h"
#include "Avionics/FlightDataSession.h"

RawWebReplay::RawWebReplay(QString logPath)
{
#ifndef VARIOQT_DOCSHOOTER
    Q_UNUSED(logPath);
    return; // Developer raw replay is opt-in; no production file/timer.
#endif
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
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    if(!mLogFile.atEnd())
    {
        QString line;
        do
        {
            line = mLogFile.readLine();
            emit logLine(line);
        }
        while (!mLogFile.atEnd() && !line.startsWith("$GVAR"));
    }
}
