#ifndef PIXELSTR_H
#define PIXELSTR_H

#include <QString>
#include <QPainter>

namespace PixelStr {
void drawStr(int x, int y, const QString &str, int height, QPainter &painter, Qt::Alignment pan = Qt::AlignLeft, int drawLimit = 0);
void drawStrWithCursor(int x, int y, const QString &str, int height, QPainter &painter, Qt::Alignment pan = Qt::AlignLeft, int cursorPos=-1);
int strWidth(QString &str, int height);
/* Draws str centred in rect in the LCD's bitmap font (crisp on the panels,
   unlike QPainter::drawText's smoothed system font). For placeholders such
   as "--" in widgets that have nothing to show yet. */
void drawCentered(const QRect &rect, const QString &str, QPainter &painter, int height = 16);
}

#endif // PIXELSTR_H
