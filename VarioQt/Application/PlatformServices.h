#ifndef VARIOQT_PLATFORM_SERVICES_H
#define VARIOQT_PLATFORM_SERVICES_H

#include <QString>

// Stateless platform effects, selected at link time. No service ownership here.
namespace PlatformServices {
void setDisplayOrientation(bool landscape);
// False preserves the existing early return when device zoneinfo is absent.
bool prepareTimezone(const QString &timezone);
}

#endif
