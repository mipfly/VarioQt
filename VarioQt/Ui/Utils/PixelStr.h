#ifndef PIXELSTR_H
#define PIXELSTR_H

#include <QString>
#include <QPainter>

namespace PixelStr {
void drawStr(int x, int y, const QString &str, int height, QPainter &painter, Qt::Alignment pan = Qt::AlignLeft, int drawLimit = 0);
void drawStrWithCursor(int x, int y, const QString &str, int height, QPainter &painter, Qt::Alignment pan = Qt::AlignLeft, int cursorPos=-1);
int strWidth(QString &str, int height);
}

#endif // PIXELSTR_H
