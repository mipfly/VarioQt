#include "TimeManager.h"

#include <QProcess>
#include <QDebug>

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
    QTime now = QTime::currentTime();
    QString dateStr = date.toString("d MMM yyyy");
    QString timeStr = now.toString("hh:mm:ss");
    QString cmd = "date -s \""+dateStr+" "+timeStr+"\"";
    qDebug()<<cmd;
#ifdef __ARMEL__
    QProcess proc;
    proc.start(cmd);
    proc.waitForFinished(-1);
#else
    Q_UNUSED (date)
#endif
}

void TimeManager::setTime(QTime time)
{
    QString cmd;
    cmd.sprintf("date -s \'%d:%d:%dZ \'",time.hour(),time.minute(),time.second());
    qDebug()<<cmd;
#ifdef __ARMEL__
    QProcess proc;
    proc.start(cmd);
    proc.waitForFinished(-1);
#else
    Q_UNUSED (time)
#endif
}

void TimeManager::setDateTime(QDate date, QTime time)
{
    QString cmd;
    cmd.sprintf("date -s \'%d-%d-%dT%d:%d:%dZ \'",date.year(),date.month(),date.day(), time.hour(),time.minute(),time.second());
    mDateSet = true;
    mTimeSet = true;
    qDebug()<<cmd;
#ifdef __ARMEL__
    system(qPrintable(cmd));
#endif
}

void TimeManager::setFixDateTimeStr(QString fixDateStr, QString fixTimeStr)
{
    if(!mTimeSet)
    {
        QTime fixTime = QTime::fromString(fixTimeStr,"hhmmss.z");
        QDate fixDate;
        fixDate = QDate::fromString(fixDateStr,"ddMMyy");
        if(fixDate.year()<2000)fixDate = fixDate.addYears(100);
        setDateTime(fixDate,fixTime);
        mTimeSet = true;
    }
    else
    {
        if(mCheckTimePostscale--<0)
        {
            mCheckTimePostscale = 10*5;
            QTime fixTime = QTime::fromString(fixTimeStr,"hhmmss.z");
            QDateTime local(QDateTime::currentDateTime());
            QDateTime UTC(local.toUTC());
            QTime systemTime = UTC.time();
            if(fixTime.secsTo(systemTime)>1)
            {
                QDate fixDate;
                fixDate = QDate::fromString(fixDateStr,"ddMMyy");
                if(fixDate.year()<2000)fixDate = fixDate.addYears(100);
                setDateTime(fixDate,fixTime);
            }
        }
    }
}
