#include "BasicVerticalSpeedBox.h"

BasicVerticalSpeedBox::BasicVerticalSpeedBox(UiElementDescriptor uiDescriptor, QWidget *parent) : MagicBox(uiDescriptor,parent)
{
    enableNumericTypography();

}

void BasicVerticalSpeedBox::setSpeed(Speed speed)
{
    if(mUiElementDescriptor.baseUnit == "ft/min")
    {
        setValue(QString::number(speed.toFeetsPerMinute(),'f',0));
    }
    else
    {
        setValue(QString::number(speed.value(),'f',1));
    }
}
