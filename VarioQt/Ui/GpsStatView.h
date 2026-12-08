#ifndef GPSSTATVIEW_H
#define GPSSTATVIEW_H

#include <QPoint>
#include <QSize>
#include "Nmea/SatelliteState.h"

class QPainter;

// Drawing of the GPS STATUS page from a satellite snapshot. Black on white only:
// nothing depends on colour, so MONO and RBW panels read the same.
namespace GpsStatView {

struct Layout { int columns, rows, capacity; };
Layout layout(const QSize &size);

// position: where the page sits on the screen, for the cut corners of the case.
void paint(QPainter &painter, const QSize &size, const QPoint &position, bool landscape,
           const SatelliteState::Snapshot &state);

}

#endif // GPSSTATVIEW_H
