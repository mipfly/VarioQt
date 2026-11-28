#include "BasicDistanceBox.h"

BasicDistanceBox::BasicDistanceBox(UiElementDescriptor uiDescriptor, QWidget *parent) : MagicBox(uiDescriptor,parent)
{
    enableNumericTypography();

}

void BasicDistanceBox::setDistance(Distance dist)
{
    if(dist.value()<=0 || dist.value()>1000000)
    {
        setValue("---");
        return;
    }
    if(mUiElementDescriptor.unit == "mi")
    {
        QString value;
        float distanceMi = dist.toMiles();
        if(distanceMi < 0.01) value = QString::number(distanceMi, 'f', 3);
        else if(distanceMi < 0.1) value = QString::number(distanceMi, 'f', 2);
        else value = QString::number(distanceMi, 'f', 1);
        setNumericState(distanceMi);
        setValue(value);
        return;
    }
    else
    {
        QString value;
        float distanceKm = dist.toKiloMeters();
        if(distanceKm < 0.1) value = QString::number(distanceKm, 'f', 2);
        else value = QString::number(distanceKm, 'f', 1);
        setNumericState(distanceKm);
        setValue(value);
        setUnit("km");
        return;
    }
}
