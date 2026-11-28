#ifndef BOXCOLOURFLAGS_H
#define BOXCOLOURFLAGS_H

#include <QColor>
#include <QString>
#include <QStringList>
#include "Ui/Utils/DisplayColors.h"

/* MagicBox colour style from the UI file's existing extra2 attribute, with the
   BRW (8735d237) contract: comma-separated flags, exact and case-sensitive,
   no whitespace trimming, any order, unknown flags (including "wr") ignored.
     "wc"  caption band not filled; caption (and in-band unit) drawn black
     "rc"  caption band DisplayColors::alertColor(), caption white; "wc" wins
     "ww"  whole box DisplayColors::warmWhite(), independent of the caption
   On the mono panel the driver turns the alert red into black and the warm
   white into white, i.e. today's default band and background. */
struct BoxColourFlags {
    bool whiteCaption = false;
    bool redCaption = false;
    bool warmBackground = false;

    static BoxColourFlags parse(const QString &extra2)
    {
        const QStringList style = extra2.split(QLatin1Char(','), Qt::SkipEmptyParts);
        BoxColourFlags f;
        f.whiteCaption = style.contains(QStringLiteral("wc"));
        f.redCaption = style.contains(QStringLiteral("rc"));
        f.warmBackground = style.contains(QStringLiteral("ww"));
        return f;
    }

    // Band fill, used only when !whiteCaption.
    QColor captionBand() const { return redCaption ? DisplayColors::alertColor() : QColor(Qt::black); }
};

#endif // BOXCOLOURFLAGS_H
