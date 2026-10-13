#include "BasicTimeBox.h"

BasicTimeBox::BasicTimeBox(UiElementDescriptor uiDescriptor,QWidget *parent) : MagicBox(uiDescriptor,parent)
{
    enableNumericTypography();
    mUiElementDescriptor = uiDescriptor;
}

void BasicTimeBox::setTime(QTime time)
{
    if(mUiElementDescriptor.extra1 == "")
        mUiElementDescriptor.extra1 = "HH:mm:ss";
    if(time.isValid())
    {
        QString value = time.toString(mUiElementDescriptor.extra1);
        setValue(value);
    }
    else
    {
        setValue("--:--");
    }
}
