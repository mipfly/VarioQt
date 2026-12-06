#ifndef UICOLORMODE_H
#define UICOLORMODE_H

#include <QString>
#include "Hardware/DisplayPanel.h"

/* COL-3C: Global UI XML colour policy, independent of the physical LCD panel
   (DisplayPanel::configuredPanel()). Parsed from <head><colorMode>...</colorMode>
   in the active UI XML document; defaults to Legacy when absent or invalid. */
enum class UiColorMode {
    Legacy = 0,
    Mono,
    Explicit
};

namespace UiColorPolicy {

inline UiColorMode parse(const QString &value, bool &valid)
{
    if (value == QLatin1String("legacy")) {
        valid = true;
        return UiColorMode::Legacy;
    }
    if (value == QLatin1String("mono")) {
        valid = true;
        return UiColorMode::Mono;
    }
    if (value == QLatin1String("explicit")) {
        valid = true;
        return UiColorMode::Explicit;
    }
    valid = false;
    return UiColorMode::Legacy;
}

inline bool builtInChromaticAllowed(DisplayPanelType panel, UiColorMode mode)
{
    return panel == DisplayPanelType::Rbw && mode == UiColorMode::Legacy;
}

inline bool xmlChromaticAllowed(DisplayPanelType panel, UiColorMode mode)
{
    return panel == DisplayPanelType::Rbw
        && (mode == UiColorMode::Legacy || mode == UiColorMode::Explicit);
}

inline bool monochromeSemanticsRequired(DisplayPanelType panel, UiColorMode mode)
{
    return panel != DisplayPanelType::Rbw || mode == UiColorMode::Mono;
}

} // namespace UiColorPolicy

#endif // UICOLORMODE_H
