#include "AvgGndSpeedBox.h"
#include "Avionics/GroundSpeedAverage.h"
#include "Avionics/AircraftManager.h"
#include <limits>

AvgGndSpeedBox::AvgGndSpeedBox(UiElementDescriptor descriptor, QWidget *parent)
    : BasicSpeedBox(descriptor, parent)
{
    bool ok = false;
    const qint64 seconds = descriptor.extra1.trimmed().toLongLong(&ok, 10);
    if (ok && seconds > 0 && seconds <= std::numeric_limits<qint64>::max() / 1000)
        mWindowMs = seconds * 1000;
    GroundSpeedAverage::instance().requestWindow(mWindowMs);
    connect(&mRefreshTimer, &QTimer::timeout, this, &AvgGndSpeedBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void AvgGndSpeedBox::refreshTimerTick()
{
    if (!AircraftManager::instance().aircraft.legacyFlightOutputsAllowed()) { setValue("--"); return; }
    GroundSpeedAverage &history = GroundSpeedAverage::instance();
    const GroundSpeedAverage::Result result = history.average(mWindowMs);
    if (result.valid)
        setSpeed(Speed(static_cast<float>(result.metersPerSecond)));
    else
        setValue("--");
}
