#include "LoggingSettings.h"
#include "Application/VarioQSettings.h"

LoggingSettings::LoggingSettings()
{
    VarioQSettings settings;
    // Default off: an instrument nobody has configured must not wear the card.
    mRawNmeaLog = settings.value("LoggingSettings/RawNmeaLog",false).toBool();
    mBatteryLog = settings.value("LoggingSettings/BatteryLog",false).toBool();
}

bool LoggingSettings::rawNmeaLog() const
{
    return mRawNmeaLog;
}

void LoggingSettings::setRawNmeaLog(bool rawNmeaLog)
{
    mRawNmeaLog = rawNmeaLog;
    VarioQSettings().setValue("LoggingSettings/RawNmeaLog",rawNmeaLog);
}

bool LoggingSettings::batteryLog() const
{
    return mBatteryLog;
}

void LoggingSettings::setBatteryLog(bool batteryLog)
{
    mBatteryLog = batteryLog;
    VarioQSettings().setValue("LoggingSettings/BatteryLog",batteryLog);
}
