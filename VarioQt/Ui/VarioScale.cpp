#include "VarioScale.h"

#include <cmath>

#include <QDebug>
#include <QPainter>
#include <QPainterPath>

#include "Ui/Utils/PixelStr.h"

inline int fractionOf(int value, int numerator, int denominator) {
    return int(double(value) * (double(numerator) / denominator));
}

VarioScale::VarioScale(UiElementDescriptor uiDescriptor, QWidget *parent) : VarioScaleUi(uiDescriptor,parent)
{
    connect(&FlightDataRouter::instance(), &FlightDataRouter::sourceStateInvalidated,
            this, [this](quint64) { update(); }, Qt::DirectConnection);
    connect(&AircraftManager::instance().aircraft,
            &Aircraft::verticalSpeedChanged,
            this,
            &VarioScale::processVerticalSpeed);
}

Speed VarioScale::passAverage()
{
    return VarioAverageManager::instance().average();
}

Speed VarioScale::passAverageMax()
{
    return VarioAverageManager::instance().averageMax();
}

Speed VarioScale::passAverageMin()
{
    return VarioAverageManager::instance().averageMin();
}

Speed VarioScale::passAverageSink()
{
    return VarioAverageManager::instance().averageSink();
}

Speed VarioScale::passAverageClimb()
{
    return VarioAverageManager::instance().averageClimb();
}

void VarioScale::paintEvent(QPaintEvent *event)
{
    const Aircraft &aircraft = AircraftManager::instance().aircraft;
    if ((aircraft.sourceStateWasReset() || aircraft.usingTypedCompatibility()) &&
        (!aircraft.available(FlightDataRouter::Field::VerticalSpeed) || !VarioAverageManager::instance().available())) {
        QPainter painter(this); painter.drawText(rect(), Qt::AlignCenter, "--"); return;
    }
    VarioScaleUi::paintEvent(event);
}
