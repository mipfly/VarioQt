#ifndef VARIOSCALE_H
#define VARIOSCALE_H

#include "VarioScaleUi.h"

#include "Avionics/AircraftManager.h"
#include "Avionics/VarioAverageManager.h"

class VarioScale : public VarioScaleUi
{
    Q_OBJECT
public:
    VarioScale(UiElementDescriptor uiDescriptor, QWidget *parent);

protected:
    Speed passAverage() override;
    Speed passAverageMax() override;
    Speed passAverageMin() override;
    Speed passAverageSink() override;
    Speed passAverageClimb() override;
};

#endif // VARIOSCALE_H
