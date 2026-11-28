#ifndef DISPLAYPANEL_H
#define DISPLAYPANEL_H

#include <QString>
#include <QVariant>

/* The LCD fitted to this OneX unit, from the "Display/Panel" setting (the BRW
   contract): "mono" for the 300x400 black/white ST7306 panel, "rbw" for the
   300x400 red/black/white ST7306 panel (YDP420H003-V3). Anything else, or no
   setting at all, means mono. There is no hardware detection.

   This is the single source for both the SPI driver (Threads/Fb2SPIThread)
   and the colour roles (Ui/Utils/DisplayColors.h): both read it once per
   process, so they always agree. */
enum class DisplayPanelType { Mono, Rbw };

namespace DisplayPanel {

static const char *const PanelKey = "Display/Panel";
static const char *const NeutralWhiteKey = "Display/NeutralWhite";

// Exact, case-sensitive match, as in BRW; every other value selects mono.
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

// Read once from VarioQSettings and cached for the life of the process.
DisplayPanelType configuredPanel();
float configuredNeutralWhite();

inline bool hasRed() { return configuredPanel() == DisplayPanelType::Rbw; }

} // namespace DisplayPanel

#endif // DISPLAYPANEL_H
