#ifndef DISPLAYCOLORS_H
#define DISPLAYCOLORS_H

#include <QColor>
#include "Hardware/DisplayPanel.h"
#include "Ui/Utils/UiColorMode.h"

/* Colours that depend on the LCD fitted (DisplayPanel::configuredPanel(), see
   Hardware/DisplayPanel.h, the same source the SPI driver uses). The
   red/black/white panel shows pure red; the mono panel's driver turns red
   into black, so drawing in alertColor() degrades to plain black there. Only
   code that would look wrong as solid black on mono (e.g. a dithered area)
   needs to ask displayHasRed(). (Ported from BRW 8735d237.)

   COL-3C separates hardware capability (displayHasRed()) from the active UI
   XML colour policy (uiColorMode()): builtInRed() is true only when the panel
   supports red AND the active UI policy permits built-in chromatic rules. */
namespace DisplayColors {

inline bool displayHasRed() { return DisplayPanel::hasRed(); }

inline UiColorMode &uiColorModeStorage()
{
    static UiColorMode mode = UiColorMode::Legacy;
    return mode;
}

inline UiColorMode uiColorMode() { return uiColorModeStorage(); }
inline void setUiColorMode(UiColorMode mode) { uiColorModeStorage() = mode; }

inline bool builtInRed()
{
    return UiColorPolicy::builtInChromaticAllowed(DisplayPanel::configuredPanel(), uiColorMode());
}

// Exactly what the driver maps to red: R high, G and B low.
inline QColor alertColor() { return QColor(255, 0, 0); }

/* The red/black/white LCD has two whites: a cool one (01), used for all
   ordinary white, and a warm, slightly pink one (00). This exact colour
   asks the driver for the warm one; the mono driver treats it as white. */
inline QColor warmWhite() { return QColor(255, 224, 192); }

} // namespace DisplayColors

#endif // DISPLAYCOLORS_H
