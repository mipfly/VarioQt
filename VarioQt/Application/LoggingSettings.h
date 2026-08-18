#ifndef LOGGINGSETTINGS_H
#define LOGGINGSETTINGS_H

/* Diagnostic logging switches, both off by default.

   These write continuously to the SD card for as long as they are on, so they
   are meant to be turned on for a debugging or measurement session and turned
   off again — see the warnings in Avionics -> NMEA log / Batt log. */
class LoggingSettings
{
public:
    LoggingSettings();

    // Every NMEA sentence -> raw.log. Rewritten from empty each time it is
    // switched on, so it holds one session only.
    bool rawNmeaLog() const;
    void setRawNmeaLog(bool rawNmeaLog);

    // Battery voltage -> raw.bat, one line per $GBAT. Appends, so it keeps
    // growing across restarts until deleted.
    bool batteryLog() const;
    void setBatteryLog(bool batteryLog);

private:
    bool mRawNmeaLog;
    bool mBatteryLog;
};

#endif // LOGGINGSETTINGS_H
