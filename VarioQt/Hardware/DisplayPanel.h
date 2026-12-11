#ifndef DISPLAYPANEL_H
#define DISPLAYPANEL_H

#include <QString>
#include <QVariant>

/* The LCD panel: "mono" for the 300x400 black/white ST7306 panel, "rbw" for
   the 300x400 red/black/white ST7306 panel (YDP420H003-V3). There is no
   hardware detection. On OneX (ARM) it is PANEL from the validated
   /etc/onex/hardware.conf (Platforms/OneX/OneXHardwareConfig.h); an invalid
   file ends the process before any LCD access, and Display/Panel is neither
   read nor written. Desktop and Simulator keep the local "Display/Panel"
   setting (the BRW contract): exactly "rbw" means rbw, anything else mono.

   This is the single source for both the SPI driver (Threads/Fb2SPIThread)
   and the colour roles (Ui/Utils/DisplayColors.h): both read it once per
   process, so they always agree. */
enum class DisplayPanelType { Mono, Rbw };

namespace DisplayPanel {

static const char *const PanelKey = "Display/Panel";
static const char *const NeutralWhiteKey = "Display/NeutralWhite";
static const char *const DiagnosticsKey = "Display/Diagnostics";
static const char *const DiagnosticsIntervalKey = "Display/DiagnosticsInterval";

/* Optional driver diagnostics (Threads/St7306DisplayStats.h): enabled only
   by an integer value other than 0 (absent, 0 or anything non-numeric: off). */
inline bool parseDiagnostics(const QVariant &value)
{
    bool ok = false;
    const int v = value.toInt(&ok);
    return ok && v != 0;
}

/* Diagnostics reporting interval in seconds: default 60, at least 10, at
   most 3600; a non-numeric value gives the default. */
static const int DiagnosticsIntervalDefault = 60;
static const int DiagnosticsIntervalMin = 10;
static const int DiagnosticsIntervalMax = 3600;
inline int parseDiagnosticsInterval(const QVariant &value)
{
    bool ok = false;
    const int v = value.toInt(&ok);
    if (!value.isValid() || !ok)
        return DiagnosticsIntervalDefault;
    return qBound(DiagnosticsIntervalMin, v, DiagnosticsIntervalMax);
}

// Desktop only. Exact, case-sensitive match, as in BRW; every other value selects mono.
inline DisplayPanelType parsePanel(const QVariant &value)
{
    return value.toString() == QLatin1String("rbw") ? DisplayPanelType::Rbw
                                                    : DisplayPanelType::Mono;
}

/* rbw only: share (0..1) of white pixels drawn in the cool white state 01
   instead of the vendor's warm 00. BRW default 1 (all cool); the value is
   clamped to 0..1 exactly as BRW does (qBound over toFloat()). */
inline float parseNeutralWhite(const QVariant &value)
{
    const float v = value.isValid() ? value.toFloat() : 1.0f;
    return qBound(0.0f, v, 1.0f);
}

// Fixed for the life of the process; all but the OneX panel come from VarioQSettings.
DisplayPanelType configuredPanel();
float configuredNeutralWhite();
bool configuredDiagnostics();
int configuredDiagnosticsInterval();

inline bool hasRed() { return configuredPanel() == DisplayPanelType::Rbw; }

} // namespace DisplayPanel

#endif // DISPLAYPANEL_H
