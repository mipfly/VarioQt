#ifndef THERMALFFT_H
#define THERMALFFT_H

#include "BasicUiElement.h"
#include "Ui/Utils/UiElementDescriptor.h"

#include <QTimer>

/* Experimental "Thermal FFT" band: the 15-minute thermal memory (ThermalMap)
   collapsed onto the 360 degrees around you. One bar per 5 degrees; ahead is
   the centre, directly behind is split to the two edges. Bar height is the
   distance-penalised mean lift remembered in that direction. */
class ThermalFft : public BasicUiElement
{
public:
    ThermalFft(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    static const int Sectors = 72;   // 360 / 5 degrees

    UiElementDescriptor mUiElementDescriptor;
    QTimer              mRefresh;

    void paintEvent(QPaintEvent *event) override;
};

#endif // THERMALFFT_H
