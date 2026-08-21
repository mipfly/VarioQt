/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "ButtonHints.h"

#include "Application/ApplicationManager.h"
#include "GlobalDefines.h"

namespace {

const int HintSize   = 15;   // side of the square plate, in pixels
const int HintMargin = 2;    // gap kept between the plate and the widget edge
const int ButtonCount = 4;

/* Orientation comes from the setting, as it does for the screen chamfers in
   ChamferUtils: the top-level window does not report the rotated size, so
   asking the widget tree gives the portrait answer in both orientations. */
bool isLandscape()
{
    return ApplicationManager::instance().landscapeMode();
}

/* Canvas size for the current orientation: 300x400 portrait, 400x300 landscape. */
QSize canvasSize()
{
    return isLandscape() ? QSize(LCD_HEIGHT, LCD_WIDTH)
                         : QSize(LCD_WIDTH,  LCD_HEIGHT);
}

} // namespace

QPoint ButtonHints::buttonCentre(const QWidget *widget, int button)
{
    Q_UNUSED ( widget )
    const QSize canvas = canvasSize();

    if (isLandscape()) {
        /* Rotated 90 degrees clockwise: the case edge is the right of the
           canvas, and button 1 — leftmost on the case — ends up at the bottom,
           so the axis runs backwards. */
        const double y = canvas.height()
                         - (button - 0.5) * canvas.height() / ButtonCount;
        return QPoint(canvas.width(), qRound(y));
    }

    const double x = (button - 0.5) * canvas.width() / ButtonCount;
    return QPoint(qRound(x), canvas.height());
}

void ButtonHints::drawHint(QWidget *widget, QPainter &painter, int button,
                           const QString &symbol)
{
    /* Widget position within the canvas, the same basis ChamferUtils works in. */
    const QPoint local = buttonCentre(widget, button) - widget->pos();
    const bool  landscape = isLandscape();

    QRect plate(0, 0, HintSize, HintSize);
    if (landscape) {
        plate.moveRight(widget->width() - HintMargin);
        plate.moveTop(local.y() - HintSize / 2);
    } else {
        plate.moveBottom(widget->height() - HintMargin);
        plate.moveLeft(local.x() - HintSize / 2);
    }

    /* A map that covers only part of the screen cannot always reach as far as
       its button, so the plate is pulled back inside the widget rather than
       drawn where it would be clipped away. */
    if (plate.left()   < HintMargin)                      plate.moveLeft(HintMargin);
    if (plate.right()  > widget->width()  - HintMargin)   plate.moveRight(widget->width()  - HintMargin);
    if (plate.top()    < HintMargin)                      plate.moveTop(HintMargin);
    if (plate.bottom() > widget->height() - HintMargin)   plate.moveBottom(widget->height() - HintMargin);

    painter.save();

    // White plate with a black frame: the glyph has to read over map detail.
    painter.setPen(QPen(QBrush(Qt::black), 1));
    painter.setBrush(Qt::white);
    painter.drawRect(plate);

    /* Drawn as bars rather than set as text: on a one-bit display a two pixel
       bar stays legible at this size where a glyph would break up. */
    const QPoint c   = plate.center();
    const int    arm = HintSize / 2 - 4;
    painter.setPen(QPen(QBrush(Qt::black), 2));
    painter.drawLine(c.x() - arm, c.y(), c.x() + arm, c.y());
    if (symbol == "+")
        painter.drawLine(c.x(), c.y() - arm, c.x(), c.y() + arm);

    painter.restore();
}

void ButtonHints::drawZoomHints(QWidget *widget, QPainter &painter)
{
    // Button 2 steps in, button 3 steps out — see DynamicUi::keyPrew/keyNext.
    drawHint(widget, painter, 2, "+");
    drawHint(widget, painter, 3, "-");
}
