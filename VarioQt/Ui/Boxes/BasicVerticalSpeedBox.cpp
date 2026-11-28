#include "BasicVerticalSpeedBox.h"

BasicVerticalSpeedBox::BasicVerticalSpeedBox(UiElementDescriptor uiDescriptor, QWidget *parent) : MagicBox(uiDescriptor,parent)
{
    enableNumericTypography();

}

void BasicVerticalSpeedBox::setSpeed(Speed speed)
{
    if(mUiElementDescriptor.baseUnit == "ft/min")
    {
        setNumericState(speed.toFeetsPerMinute());
        setValue(QString::number(speed.toFeetsPerMinute(),'f',0));
    }
    else
    {
        setNumericState(speed.value());
        setValue(QString::number(speed.value(),'f',1));
    }
}
