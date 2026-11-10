#ifndef VARIOSCALE_H
#define VARIOSCALE_H

#include "VarioScaleUi.h"
#include "Demo/DemoFlightHistory.h"

#include "Avionics/AircraftManager.h"
#include "Avionics/VarioAverageManager.h"

class VarioScale : public VarioScaleUi
{
    Q_OBJECT
public:
    VarioScale(UiElementDescriptor uiDescriptor, QWidget *parent, DemoFlightHistory *demo = nullptr);

private:
    QPointer<DemoFlightHistory> mDemo;
    void refreshDemo();
protected:
    bool optionalStatisticsAvailable() const override;
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    Speed passAverage() override;
    Speed passAverageMax() override;
    Speed passAverageMin() override;
    Speed passAverageSink() override;
    Speed passAverageClimb() override;
};

#endif // VARIOSCALE_H
