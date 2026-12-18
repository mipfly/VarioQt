#ifndef TERMALCENTERING_H
#define TERMALCENTERING_H

#include "BasicUiElement.h"
#include "Demo/DemoFlightHistory.h"
#include "Ui/Utils/UiElementDescriptor.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Speed.h"
#include "Ui/Utils/ThermalRenderingState.h"
#include "Avionics/FlightTrail.h"

class TermalCentering : public BasicUiElement
{
public:
    TermalCentering(UiElementDescriptor uiDescriptor, QWidget *parent, DemoFlightHistory *demo = nullptr);
    // RBW only: trail markers recorded with climb strictly above this are red.
    static constexpr double StrongClimbMps = 1.0;

private:
    QPointer<DemoFlightHistory> mDemo;
    void refreshDemo();
    UiElementDescriptor mUiElementDescriptor;
    Angle mCourse;
    /* mCourse holds a real course. The GNSS drops the course whenever the
       glider is slow or stops; the assistant then keeps drawing with the last
       course instead of disappearing. Cleared only on a source reset/change. */
    bool mCourseKnown = false;
    Speed mVerticalSpeed;

    double mMetersToPixels = 0.5;
    double mDemoMetersToPixels = 0.5;
    quint64 mDemoGeneration = 0;
    qint64 mDemoGpsUtc = -1;
    QPointer<FlightDataRouter> mSourceRouter;
    quint64 mSourceGeneration = 0;
    qint64 mVisualTimeMs = -1;
    void refreshSource();
    void resetVisualState();
    void observeVisuals(const QList<FlightTrailPoint> &trail, Coord center, qint64 now, bool demo);

    // Smoothed wind, kept as a flow vector (north,east m/s) so a new estimate
    // eases the advected path over instead of snapping it.
    ThermalWindFlow mWind;

    QPixmap mWindSockImg;

    void paintEvent(QPaintEvent *event)override;

public slots:
    void pushCourse(Angle course);
};

#endif // TERMALCENTERING_H
