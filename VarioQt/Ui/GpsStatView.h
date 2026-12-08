#ifndef GPSSTATVIEW_H
#define GPSSTATVIEW_H

#include <QPoint>
#include <QSize>
#include <QVector>
#include "Nmea/SatelliteState.h"

class QPainter;

// Drawing of the GPS STATUS page from a satellite snapshot. Black on white only:
// nothing depends on colour, so MONO and RBW panels read the same.
namespace GpsStatView {

struct Layout { int columns, rows, capacity; };
Layout layout(const QSize &size);

// The satellites to list: the strongest ones with signal, at most capacity of
// them, then ordered by constellation and number so that rows keep their place
// while only the signal values change.
QVector<SatelliteState::Satellite> rows(const SatelliteState::Snapshot &state, int capacity);

// position: where the page sits on the screen, for the cut corners of the case.
void paint(QPainter &painter, const QSize &size, const QPoint &position, bool landscape,
           const SatelliteState::Snapshot &state);

}

#endif // GPSSTATVIEW_H
