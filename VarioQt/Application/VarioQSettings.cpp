#include "VarioQSettings.h"

VarioQSettings::VarioQSettings() :
#ifdef __ARMEL__
    QSettings("/mnt/mipfly/settings.ini",QSettings::IniFormat)
#else
    QSettings()
#endif
{

}
