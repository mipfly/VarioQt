#include "Application/PlatformServices.h"
#if !defined(VARIOQT_DESKTOP) || defined(__arm__) || defined(__aarch64__)
#error Desktop services require the native Desktop target
#endif
#include "Hardware/HardwareManager.h"
#include "Application/TimezoneManager.h"

// Preserve Desktop's unstarted GPIO/framebuffer/input state. Members and their
// existing teardown remain owned by HardwareManager, without replacement objects.
void HardwareManager::initializePlatformHardware() {}
void HardwareManager::startPlatformInput() {}

void PlatformServices::setDisplayOrientation(bool landscape)
{
    Q_UNUSED(landscape);
}

// Called at startup to restore the previously saved timezone.
void TimezoneManager::setTiemzone()
{
    VarioQSettings settings;
    const QString tzName = settings.value("TimezoneManager/TimezoneName", "UTC").toString();
    setSystemTimezone(tzName);
}

bool PlatformServices::prepareTimezone(const QString &timezone)
{
    Q_UNUSED(timezone);
    return true; // host changes only private settings and the process-local TZ
}
