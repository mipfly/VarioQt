#ifndef BASICDISTANCEBOX_H
#define BASICDISTANCEBOX_H

#include "../MagicBox.h"
#include "Ui/Utils/UiElementDescriptor.h"

#include "UnitsUtils/Distance.h"

class BasicDistanceBox : public MagicBox
{
public:
    BasicDistanceBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);

protected:
    void setDistance(Distance dist);
};

#endif // BASICDISTANCEBOX_H
