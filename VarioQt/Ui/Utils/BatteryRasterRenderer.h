// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef BATTERY_RASTER_RENDERER_H
#define BATTERY_RASTER_RENDERER_H
#include <QImage>
#include "BatteryPresentationBinding.h"

// Stateless native rasters only. Call the binding's CURRENT value() before
// rendering; neither these images nor an older Value grants source authority.
// Charging is deliberately absent from the detached presentation contract.
namespace BatteryRasterRenderer {
QImage graphic(const BatteryPresentationBinding::Value &value); // 28 x 12
QImage percent(const BatteryPresentationBinding::Value &value); // 24 x 12
}
#endif
