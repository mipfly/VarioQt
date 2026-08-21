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

#ifndef BUTTONHINTS_H
#define BUTTONHINTS_H

#include <QPainter>
#include <QPoint>
#include <QWidget>

/* On-screen labels for the four case buttons.

   The buttons share one edge of the case. In portrait that edge is the bottom
   of the screen, button 1 on the left; in landscape the framebuffer is turned
   90 degrees clockwise, which puts the same edge on the right of the canvas
   with button 1 at the bottom. Both cases are worked out from the top-level
   window geometry, so nothing here has to be told which way round the device
   is, and a widget covering only part of the screen still lines its labels up
   with the buttons themselves. */
namespace ButtonHints {

/* Centre of a button (1..4) in top-level window coordinates, on the case edge. */
QPoint buttonCentre(const QWidget *widget, int button);

/* Draws one label inside the widget, against the edge the buttons are on and
   aligned with that button. */
void drawHint(QWidget *widget, QPainter &painter, int button, const QString &symbol);

/* The zoom pair: "+" on button 2, "-" on button 3 — the two the maps zoom with
   once button 4 has turned zoom mode on. */
void drawZoomHints(QWidget *widget, QPainter &painter);

}

#endif // BUTTONHINTS_H
