#ifndef THERMALCENTERFFT_H
#define THERMALCENTERFFT_H

#include "BasicUiElement.h"
#include "Ui/Utils/UiElementDescriptor.h"

#include <QTimer>

/* Real-time thermal-centering band. Like ThermalFft, but built from the raw
   un-merged fixes of the last ~45 s, one bar per degree, and each fix is
   wind-advected by its own age so the lift is shown where it is now relative to
   you (the air-mass / dead-reckoning frame). Ahead is the centre. */
class ThermalCenterFft : public BasicUiElement
{
public:
    ThermalCenterFft(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    static const int Sectors = 360;   // one bar per degree

    UiElementDescriptor mUiElementDescriptor;
    QTimer              mRefresh;

    // Smoothed wind flow vector (north,east m/s) so estimate changes ease in.
    double mWindFx = 0.0, mWindFy = 0.0;
    bool   mWindInit = false;

    void paintEvent(QPaintEvent *event) override;
};

#endif // THERMALCENTERFFT_H
