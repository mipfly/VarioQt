#include "Hardware/DisplayPanel.h"

#include "Application/VarioQSettings.h"
#ifdef __ARMEL__
#include "Platforms/OneX/OneXHardwareConfig.h"
#endif

namespace DisplayPanel {

DisplayPanelType configuredPanel()
{
#ifdef __ARMEL__
    // OneX: the validated /etc/onex/hardware.conf only, never settings.ini.
    return OneX::requireHardwareConfig().panel;
#else
    static const DisplayPanelType panel =
            parsePanel(VarioQSettings().value(PanelKey, QStringLiteral("mono")));
    return panel;
#endif
}

float configuredNeutralWhite()
{
    static const float neutral =
            parseNeutralWhite(VarioQSettings().value(NeutralWhiteKey, 1.0));
    return neutral;
}

bool configuredDiagnostics()
{
    static const bool enabled = parseDiagnostics(VarioQSettings().value(DiagnosticsKey, 0));
    return enabled;
}

int configuredDiagnosticsInterval()
{
    static const int seconds = parseDiagnosticsInterval(VarioQSettings().value(DiagnosticsIntervalKey));
    return seconds;
}

} // namespace DisplayPanel
