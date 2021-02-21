#ifndef MSLHEIGHTBOX_H
#define MSLHEIGHTBOX_H

#include <QTimer>

#include "BasicHeightBox.h"

class MslHeightBox : public BasicHeightBox
{
public:
    MslHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // GPSHEIGHTBOX_H
