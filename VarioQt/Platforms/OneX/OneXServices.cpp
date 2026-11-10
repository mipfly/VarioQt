#include "Application/PlatformServices.h"
#if defined(VARIOQT_DESKTOP) || defined(VARIOQT_DESKTOP_IGC) || defined(VARIOQT_DESKTOP_SIMULATOR)
#error OneX services cannot be compiled in a Desktop target
#endif
#include "Hardware/HardwareManager.h"
#include "Application/TimezoneManager.h"
#include <QFile>
#include <QDebug>

static const QString kZoneinfoBase = QStringLiteral("/usr/share/zoneinfo/posix/");

void HardwareManager::initializePlatformHardware()
{
#ifdef __ARMEL__
    btn1.setDirection(SysGpio::PinDirection::Input);
    btn2.setDirection(SysGpio::PinDirection::Input);
    btn3.setDirection(SysGpio::PinDirection::Input);
    btnPower.setDirection(SysGpio::PinDirection::Input);

    btn1.setLongPressTimeout(300,25);
    btn2.setLongPressTimeout(300,25);
    btn3.setLongPressTimeout(300,25);
    btnPower.setLongPressTimeout(250,50);
    fbThread.start();
#endif
}

void HardwareManager::startPlatformInput()
{
    inputThread.start();
}

void PlatformServices::setDisplayOrientation(bool landscape)
{
#ifdef __ARMEL__
    HardwareManager::instance().fbThread.setLandscapeMode(landscape);
#else
    Q_UNUSED(landscape);
#endif
}

// Called at startup to restore the previously saved timezone.
void TimezoneManager::setTiemzone()
{
#ifdef __ARMEL__
    VarioQSettings settings;
    const QString tzName = settings.value("TimezoneManager/TimezoneName", "UTC").toString();
    setSystemTimezone(tzName);
#endif
}

bool PlatformServices::prepareTimezone(const QString &tzName)
{
    // 1. Persist across reboots: symlink /etc/localtime → zoneinfo file.
    const QString zoneFile = kZoneinfoBase + tzName;
    if (!QFile::exists(zoneFile)) {
        qWarning() << "TimezoneManager: zoneinfo file not found:" << zoneFile;
        return false;
    }
    QFile::remove("/etc/localtime");
    if (!QFile::link(zoneFile, "/etc/localtime"))
        qWarning() << "TimezoneManager: failed to symlink /etc/localtime ->" << zoneFile;

    return true;
}
