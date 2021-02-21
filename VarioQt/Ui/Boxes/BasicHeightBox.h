#ifndef BASICHEIGHTBOX_H
#define BASICHEIGHTBOX_H

#include "../MagicBox.h"
#include "Ui/Utils/UiElementDescriptor.h"

#include "UnitsUtils/Height.h"

class BasicHeightBox : public MagicBox
{
public:
    BasicHeightBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);
protected:
    void setHeight(Height height);
};

#endif // BASICHEIGHTBOX_H
