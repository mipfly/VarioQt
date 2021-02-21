#ifndef BASICTIMEBOX_H
#define BASICTIMEBOX_H

#include "../MagicBox.h"
#include "Ui/Utils/UiElementDescriptor.h"
#include <QTime>

class BasicTimeBox : public MagicBox
{
    UiElementDescriptor mUiElementDescriptor;
public:
    BasicTimeBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);
    void setTime(QTime time);
};

#endif // BASICTIMEBOX_H
