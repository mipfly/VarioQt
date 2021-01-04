#include "BasicTimeBox.h"

BasicTimeBox::BasicTimeBox(UiElementDescriptor uiDescriptor,QWidget *parent) : MagicBox(uiDescriptor,parent)
{
    mUiElementDescriptor = uiDescriptor;
}

void BasicTimeBox::setTime(QTime time)
{
    if(mUiElementDescriptor.extra1 == "HH:MM:SS")
    {
        if(time.isValid())
        {
            QString value = time.toString("HH:mm:ss");
            setValue(value);
        }
        else
        {
            setValue("--:--:--");
        }
    }
    else if(mUiElementDescriptor.extra1 == "HH:MM:SS")
    {
        if(time.isValid())
        {
            QString value = time.toString("HH:mm");
            setValue(value);
        }
        else
        {
            setValue("--:--");
        }
    }
}
