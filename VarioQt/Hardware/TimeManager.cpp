#include "Avionics/FlightDataSession.h"
#include "TimeManager.h"

#include <QDebug>
#ifdef VARIOQT_DESKTOP
#include "Desktop/DesktopSimClock.h"
#endif

#ifdef __ARMEL__
#include <sys/time.h>
#include <errno.h>
#endif

TimeManager::TimeManager(QObject *parent) : QObject(parent)
{
}

bool TimeManager::dateSet() const
{
    return mDateSet;
}

bool TimeManager::dateTimeSet() const
{
    return mDateSet && mTimeSet;  // logical AND, not bitwise
}

bool TimeManager::timeSet() const
{
    return mTimeSet;
}

// Sets only the date component, preserving the current UTC time.
void TimeManager::setDate(QDate date)
{
    QDateTime current = QDateTime::currentDateTimeUtc();
    setDateTime(date, current.time());
}

// Sets only the time component, preserving the current UTC date.
void TimeManager::setTime(QTime time)
{
    QDateTime current = QDateTime::currentDateTimeUtc();
    setDateTime(current.date(), time);
}

// Core setter — uses settimeofday() directly to avoid BusyBox date format issues.
// date and time are interpreted as UTC.
void TimeManager::setDateTime(QDate date, QTime time)
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    if (!date.isValid() || !time.isValid()) {
        qWarning() << "TimeManager::setDateTime: invalid date or time";
        return;
    }

    QDateTime dt(date, time, Qt::UTC);

#ifdef __ARMEL__
    struct timeval tv;
    tv.tv_sec  = static_cast<time_t>(dt.toSecsSinceEpoch());
    tv.tv_usec = 0;
    if (settimeofday(&tv, nullptr) != 0) {
        qWarning() << "TimeManager: settimeofday failed, errno=" << errno;
        return;
    }
#endif

    qDebug() << "TimeManager: system time set to" << dt.toString(Qt::ISODate);
    mDateSet = true;
    mTimeSet = true;
}

// Called with raw NMEA date/time strings, e.g. fixDateStr="280326", fixTimeStr="103045.00"
void TimeManager::setFixDateTimeStr(QString fixDateStr, QString fixTimeStr)
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    auto parseFixTime = [&]() -> QTime {
        // NMEA format: hhmmss.zz  (milliseconds field may be absent)
        return QTime::fromString(fixTimeStr, fixTimeStr.contains('.') ? "hhmmss.z" : "hhmmss");
    };

    auto parseFixDate = [&]() -> QDate {
        QDate d = QDate::fromString(fixDateStr, "ddMMyy");
        if (d.isValid() && d.year() < 2000)
            d = d.addYears(100);  // 2-digit year rollover
        return d;
    };

    if (!mTimeSet) {
        QTime fixTime = parseFixTime();
        QDate fixDate = parseFixDate();
        if (!fixTime.isValid() || !fixDate.isValid()) {
            qWarning() << "TimeManager: failed to parse GPS fix strings:"
                       << fixDateStr << fixTimeStr;
            return;
        }
        setDateTime(fixDate, fixTime);  // also sets mDateSet/mTimeSet
    }
    else {
        // Periodically re-sync if the GPS clock drifts from system clock by >1 s.
        if (--mCheckTimePostscale <= 0) {
            mCheckTimePostscale = 10 * 5;

            QTime fixTime = parseFixTime();
            if (!fixTime.isValid())
                return;

            QTime systemTime = QDateTime::currentDateTimeUtc().time();
#ifdef VARIOQT_DESKTOP
            if (DesktopSimClock::instance().isActive())
                systemTime = DesktopSimClock::instance().currentUtcTime();
#endif
            if (qAbs(fixTime.secsTo(systemTime)) > 1) {
                QDate fixDate = parseFixDate();
                if (fixDate.isValid())
                    setDateTime(fixDate, fixTime);
            }
        }
    }
}
