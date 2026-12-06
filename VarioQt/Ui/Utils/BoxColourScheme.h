#ifndef BOXCOLOURSCHEME_H
#define BOXCOLOURSCHEME_H

#include <QColor>
#include <QString>
#include "Hardware/DisplayPanel.h"
#include "Ui/Utils/BoxColourFlags.h"
#include "Ui/Utils/DisplayColors.h"
#include "Ui/Utils/UiColorMode.h"
#include "Ui/Utils/UiElementDescriptor.h"

/* M7D.1: independent MagicBox foreground/background colours.

   XML (all optional, exact case-sensitive symbolic names, no RGB):
     captionFg  caption text            captionBg  caption band (0,0,W-1,14)
     valueFg    value, unit, "--"       valueBg    body below the band (whole box without caption)
   Names: "white", "black", "red", "warmWhite". Anything else is ignored.

   Resolution, per region (caption, value):
     1. MagicBox defaults: caption white on a black band, value black on the
        unfilled (white) box.
     2. extra2 (BoxColourFlags, BRW): wc leaves the band unfilled with black
        text, rc makes the band red, ww fills the whole box warm white.
     3. Valid explicit attributes replace only their own role. An explicit
        captionBg always fills the band (also with wc); an unfilled region's
        background is what shows through it (warm white with ww, else white).
        If the region's foreground then equals its background, the whole
        region keeps its inherited (step 2) style.
     4. Display adaptation & RBW-exclusive policy:
        - On Mono (panel != DisplayPanelType::Rbw), explicit XML colour
          attributes and numeric-trigger colour overrides are ignored; the
          widget resolves identically to having those attributes absent,
          preserving legacy defaults and extra2 (wc, rc, ww) flags.
        - On RBW, if the foreground and background reach the panel with the
          same tone (light: white/warm white, dark: black, red), the
          background is kept and the foreground becomes the opposite tone.
          The tone is taken from what the ST7306 classifiers make of the colour
          in the given theme (Threads/St7306FramePacking.h), not from its RGB.
   A region without a valid explicit colour renders exactly as in M7B. */
namespace BoxColours {

using Colour = UiElementDescriptor::BoxColour;

inline Colour parse(const QString &name)
{
    if (name == QLatin1String("white")) return Colour::White;
    if (name == QLatin1String("black")) return Colour::Black;
    if (name == QLatin1String("red")) return Colour::Red;
    if (name == QLatin1String("warmWhite")) return Colour::WarmWhite;
    return Colour::Unset;
}

inline QColor rgb(Colour c)
{
    switch (c) {
    case Colour::Black: return QColor(Qt::black);
    case Colour::Red: return DisplayColors::alertColor();
    case Colour::WarmWhite: return DisplayColors::warmWhite();
    default: return QColor(Qt::white);
    }
}

inline QColor resolveIndicatorColor(Colour explicitColor, DisplayPanelType panel,
                                    UiColorMode mode, bool builtInDefaultRed = false)
{
    if (explicitColor != Colour::Unset) {
        if (UiColorPolicy::xmlChromaticAllowed(panel, mode))
            return rgb(explicitColor);
        return QColor(Qt::black);
    }
    if (builtInDefaultRed && UiColorPolicy::builtInChromaticAllowed(panel, mode))
        return DisplayColors::alertColor();
    return QColor(Qt::black);
}

enum class Tone { Light, Dark, Red };

/* How the panel shows the colour. Mono: the driver threshold makes black and
   red ink, white and warm white paper; the dark theme swaps the two. RBW:
   red and warm white keep their own codes in either theme; black and white
   follow the threshold, so the dark theme swaps them. */
inline Tone tone(Colour c, DisplayPanelType panel, bool darkTheme)
{
    if (panel == DisplayPanelType::Rbw) {
        if (c == Colour::Red) return Tone::Red;
        if (c == Colour::WarmWhite) return Tone::Light;
    }
    const bool ink = c == Colour::Black || c == Colour::Red;
    return ink != darkTheme ? Tone::Dark : Tone::Light;
}

// The colour that reaches the panel as the given light/dark tone.
inline Colour withTone(Tone t, bool darkTheme)
{
    const bool wantDark = t == Tone::Dark;
    return wantDark != darkTheme ? Colour::Black : Colour::White;
}

inline Colour monoMapped(Colour c)
{
    return (c == Colour::Black || c == Colour::Red) ? Colour::Black : Colour::White;
}

/* One foreground/background region. bgFilled says whether the region paints
   its background or shows what lies below it (bg is then that colour). */
struct Region {
    Colour fg = Colour::Black, bg = Colour::White;
    bool bgFilled = false;
    bool adapted = false;   // an explicit colour applies
};

/* Reusable for any foreground/background pair: inherited style, optional
   explicit overrides (Unset = absent or invalid), the panel and the theme. */
inline Region resolveRegion(const Region &inherited, Colour explicitFg, Colour explicitBg,
                            DisplayPanelType panel, bool darkTheme,
                            UiColorMode mode = UiColorMode::Legacy)
{
    // COL-2 / COL-3C: explicit XML colours and trigger overrides apply only on RBW
    // when the UI colour mode is Legacy or Explicit (ignored on Mono panel or Mono mode).
    if (!UiColorPolicy::xmlChromaticAllowed(panel, mode)) return inherited;
    if (explicitFg == Colour::Unset && explicitBg == Colour::Unset) return inherited;
    Region r = inherited;
    if (explicitFg != Colour::Unset) r.fg = explicitFg;
    if (explicitBg != Colour::Unset) { r.bg = explicitBg; r.bgFilled = true; }
    if (r.fg == r.bg) return inherited;   // identical: keep the inherited style
    r.adapted = true;
    if (panel == DisplayPanelType::Mono) {
        r.fg = monoMapped(r.fg);
        if (explicitBg != Colour::Unset) r.bg = monoMapped(r.bg);
    }
    const Tone bgTone = tone(r.bg, panel, darkTheme);
    if (tone(r.fg, panel, darkTheme) == bgTone)
        r.fg = withTone(bgTone == Tone::Light ? Tone::Dark : Tone::Light, darkTheme);
    return r;
}

} // namespace BoxColours

/* The resolved colours one MagicBox paint uses. Without explicit colours
   every field is exactly the M7B style. */
struct BoxColourScheme {
    bool warmBox = false;                 // M7B ww: whole box, before everything
    bool bodyFill = false;                // explicit valueBg, body below the band
    QColor bodyBg;
    bool bandFill = true;                 // caption band (0,0,W-1,14)
    bool bandExplicit = false;            // explicit captionBg: border redrawn on top
    QColor band;
    QColor captionText;
    QColor valueInk;                      // value, body unit, "--" marker
    QColor bandUnitInk;                   // legacy unit drawn in the caption band

    static BoxColourScheme resolve(const BoxColourFlags &flags, const UiElementDescriptor &d,
                                   DisplayPanelType panel, bool darkTheme)
    {
        return resolve(flags, d, panel, darkTheme, d.colorMode);
    }

    static BoxColourScheme resolve(const BoxColourFlags &flags, const UiElementDescriptor &d,
                                   DisplayPanelType panel, bool darkTheme, UiColorMode mode)
    {
        using namespace BoxColours;
        const bool monoRbw = (panel == DisplayPanelType::Rbw) && (mode == UiColorMode::Mono);
        const Colour under = (flags.warmBackground && !monoRbw) ? Colour::WarmWhite : Colour::White;
        Region capIn;
        capIn.fg = flags.whiteCaption ? Colour::Black : Colour::White;
        capIn.bg = flags.whiteCaption ? under : ((flags.redCaption && !monoRbw) ? Colour::Red : Colour::Black);
        capIn.bgFilled = !flags.whiteCaption;
        Region valIn;
        valIn.fg = Colour::Black; valIn.bg = under; valIn.bgFilled = false;

        const Region cap = resolveRegion(capIn, d.captionFg, d.captionBg, panel, darkTheme, mode);
        const Region val = resolveRegion(valIn, d.valueFg, d.valueBg, panel, darkTheme, mode);

        BoxColourScheme s;
        s.warmBox = flags.warmBackground && !monoRbw;
        s.bandFill = cap.bgFilled;
        s.bandExplicit = cap.adapted && d.captionBg != Colour::Unset;
        // Inherited band keeps BoxColourFlags::captionBand(), except RBW+Mono uses black.
        s.band = s.bandExplicit ? rgb(cap.bg) : (monoRbw ? QColor(Qt::black) : flags.captionBand());
        s.captionText = rgb(cap.fg);
        s.bodyFill = val.adapted && d.valueBg != Colour::Unset;
        s.bodyBg = rgb(val.bg);
        s.valueInk = rgb(val.fg);
        s.bandUnitInk = s.captionText;
        if (val.adapted && d.valueFg != Colour::Unset) {
            // valueFg also colours a unit drawn in the band, if it shows there.
            Colour unit = d.valueFg;
            if (panel == DisplayPanelType::Mono) unit = monoMapped(unit);
            if (unit != cap.bg && tone(unit, panel, darkTheme) != tone(cap.bg, panel, darkTheme))
                s.bandUnitInk = rgb(unit);
        }
        return s;
    }
};

#endif // BOXCOLOURSCHEME_H
