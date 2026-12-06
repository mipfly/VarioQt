#ifndef STATUSINDICATORCOLOURS_H
#define STATUSINDICATORCOLOURS_H

#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QString>
#include "Threads/St7306FramePacking.h"
#include "Ui/Utils/DisplayColors.h"

/* M7D.3: automatic alert colour for the status indicators (legacy Battery,
   BatteryGraphic, BatteryPercent, GPSBox, BNEPBox).

   Each widget keeps its own state predicate and picture. When its alert state
   holds and the panel has red (DisplayColors::displayHasRed()), the picture's
   foreground (the pixels the mono driver shows as ink, St7306::monoPixelOn in
   the light theme) is drawn in DisplayColors::alertColor(). Paper pixels,
   alpha and pixels a widget never paints are left alone. Without red, or
   outside the alert state, the widget runs its unchanged pre-M7D.3 code path,
   so mono output is pixel-identical. */
namespace StatusIndicatorColours {

// Approved critical level: a valid percentage at or below it is critical.
static const int BatteryCriticalPercent = 10;

inline bool batteryCritical(bool percentageValid, int percentage)
{
    return percentageValid && percentage >= 0 && percentage <= BatteryCriticalPercent;
}

// The alert colour applies: alert state, panel that can show red, and Legacy UI colour mode.
inline bool alert(bool alertState)
{
    return alertState && DisplayColors::builtInRed();
}

inline bool isInk(QRgb pixel)
{
    return St7306::monoPixelOn(pixel & 0xFFFFFFu, false);
}

// Copy of the picture with its ink pixels in the alert colour.
inline QImage alertInk(const QImage &source)
{
    const QRgb red = DisplayColors::alertColor().rgb();
    if (source.colorCount() > 0) {
        QImage image = source;   // indexed: recolour the palette, keep the mask
        for (int i = 0; i < image.colorCount(); ++i) {
            const QRgb c = image.color(i);
            if (isInk(c)) image.setColor(i, qRgba(qRed(red), qGreen(red), qBlue(red), qAlpha(c)));
        }
        return image;
    }
    QImage image = source.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < image.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x)
            if (isInk(line[x])) line[x] = qRgba(qRed(red), qGreen(red), qBlue(red), qAlpha(line[x]));
    }
    return image;
}

// Draws a bitmap indicator at (0,0): unchanged QPixmap path unless alert().
inline void drawBitmap(QPainter &painter, const QString &path, bool alertState)
{
    if (alert(alertState)) {
        painter.drawImage(QPoint(0, 0), alertInk(QImage(path)));
        return;
    }
    QPixmap image(path);
    painter.drawPixmap(QPoint(0, 0), image);
}

} // namespace StatusIndicatorColours

#endif // STATUSINDICATORCOLOURS_H
