#include "TimeManager.h"

#include <QProcess>

TimeManager::TimeManager(QObject *parent) : QObject(parent)
{

}

bool TimeManager::dateSet() const
{
    return mDateSet;
}

bool TimeManager::dateTimeSet() const
{
    return mDateSet & mTimeSet;
}

bool TimeManager::timeSet() const
{
    return mTimeSet;
}

void TimeManager::setDate(QDate date)
{
#ifdef __ARMEL__
    QString cmd;
    cmd.sprintf("date -s \'%d-%d-%dT \'",date.year(),date.month(),date.day());
    QProcess proc;
    proc.start(cmd);
    proc.waitForFinished(-1);
#else
    Q_UNUSED (date)
#endif
}

void TimeManager::setTime(QTime time)
{
#ifdef __ARMEL__
    QString cmd;
    cmd.sprintf("date -s \'%d:%d:%dZ \'",time.hour(),time.minute(),time.second());
    QProcess proc;
    proc.start(cmd);
    proc.waitForFinished(-1);
#else
    Q_UNUSED (time)
#endif
}

void TimeManager::setFixDateStr(QString fixDateStr)
{
    if(!mDateSet)
    {
        QDate fixDate;
        fixDate = QDate::fromString(fixDateStr,"ddMMyy");
        if(fixDate.isValid())
        {
            setDate(fixDate);
            mDateSet = true;
        }
    }
}

void TimeManager::setFixTimeStr(QString fixTimeStr)
{
    if(!mTimeSet)
    {
        QTime fixTime = QTime::fromString(fixTimeStr,"hhmmss.zzz");
        setTime(fixTime);
        mTimeSet = true;
    }
    else
    {
        if(mCheckTimePostscale--<0)
        {
            mCheckTimePostscale = 10*5;
            QTime fixTime = QTime::fromString(fixTimeStr,"hhmmss.zzz");
            QTime systemTime = QTime::currentTime();
            if(fixTime.secsTo(systemTime)>1)
            {
                setTime(fixTime);
            }
        }
    }
}
