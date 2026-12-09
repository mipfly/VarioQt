#include "VarioScale.h"
#ifdef VARIOQT_DESKTOP_IGC
#include "Desktop/DesktopIgc.h"
#endif
#include "Application/SimulationPolicy.h"
#include <limits>

#include <cmath>

#include <QDebug>
#include <QPainter>
#include <QPainterPath>

#include "Ui/Utils/PixelStr.h"

inline int fractionOf(int value, int numerator, int denominator) {
    return int(double(value) * (double(numerator) / denominator));
}

VarioScale::VarioScale(UiElementDescriptor uiDescriptor, QWidget *parent, DemoFlightHistory *demo)
    : VarioScaleUi(uiDescriptor,parent), mDemo(demo ? demo : SimulationPolicy::demoHistory())
{
    if (mDemo) connect(mDemo.data(),&DemoFlightHistory::changed,this,&VarioScale::refreshDemo);
    refreshDemo();
#ifdef VARIOQT_DESKTOP_IGC
    // Typed IGC does not emit the legacy scalar verticalSpeedChanged signal.
    // Consume the same qualified model used by the temporal managers.
    connect(&AircraftManager::instance().aircraft, &Aircraft::primaryCompatibilityCommitted,
            this, [this](quint64) { refreshDemo(); }, Qt::DirectConnection);
#endif
    connect(&FlightDataRouter::instance(), &FlightDataRouter::sourceStateInvalidated,
            this, [this](quint64) { update(); }, Qt::DirectConnection);
    connect(&AircraftManager::instance().aircraft,
            &Aircraft::verticalSpeedChanged,
            this,
            &VarioScale::processVerticalSpeed);
}

Speed VarioScale::passAverage()
{
    if ((mDemo && mDemo->demoActive())) return Speed(std::numeric_limits<float>::quiet_NaN());
    return VarioAverageManager::instance().average();
}

Speed VarioScale::passAverageMax()
{
    if ((mDemo && mDemo->demoActive())) return Speed(std::numeric_limits<float>::quiet_NaN());
    return VarioAverageManager::instance().averageMax();
}

Speed VarioScale::passAverageMin()
{
    if ((mDemo && mDemo->demoActive())) return Speed(std::numeric_limits<float>::quiet_NaN());
    return VarioAverageManager::instance().averageMin();
}

Speed VarioScale::passAverageSink()
{
    if ((mDemo && mDemo->demoActive())) return Speed(std::numeric_limits<float>::quiet_NaN());
    return VarioAverageManager::instance().averageSink();
}

Speed VarioScale::passAverageClimb()
{
    if ((mDemo && mDemo->demoActive())) return Speed(std::numeric_limits<float>::quiet_NaN());
    return VarioAverageManager::instance().averageClimb();
}

void VarioScale::refreshDemo() {
    if ((mDemo && mDemo->demoActive())) {
        const auto state = mDemo->snapshot();
        if (state.verticalSpeedValid) processVerticalSpeed(Speed(state.verticalSpeedMps));
        else update();
    }
#ifdef VARIOQT_DESKTOP_IGC
    else if (DesktopIgc::requested()
            && FlightDataRouter::instance().transitionToken().origin == FlightSourceOrigin::Replay
            && AircraftManager::instance().aircraft.flightProcessingAllowed()
            && AircraftManager::instance().aircraft.available(FlightDataRouter::Field::VerticalSpeed)) {
        processVerticalSpeed(AircraftManager::instance().aircraft.verticalSpeed());
    }
#endif
    else update();
}
bool VarioScale::optionalStatisticsAvailable() const {
    return !(mDemo && mDemo->demoActive()); // DEMO has no source-qualified average/extrema yet
}
void VarioScale::resizeEvent(QResizeEvent *event) {
    VarioScaleUi::resizeEvent(event);
    // Page creation can deliver resize after constructor snapshot restoration.
    // Recompute the admitted raw bar with the final scale before first paint.
    refreshDemo();
}
void VarioScale::paintEvent(QPaintEvent *event)
{
    if ((mDemo && mDemo->demoActive())) {
        if (!mDemo->snapshot().verticalSpeedValid) {
            QPainter painter(this); painter.drawText(rect(),Qt::AlignCenter,"--"); return;
        }
        VarioScaleUi::paintEvent(event); return;
    }
    const Aircraft &aircraft = AircraftManager::instance().aircraft;
    if ((aircraft.sourceStateWasReset() || aircraft.usingTypedCompatibility()) &&
        (!aircraft.available(FlightDataRouter::Field::VerticalSpeed) || !VarioAverageManager::instance().available())) {
        QPainter painter(this); painter.drawText(rect(), Qt::AlignCenter, "--"); return;
    }
    VarioScaleUi::paintEvent(event);
}
