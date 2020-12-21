#ifndef GPSHEIGHTBOX_H
#define GPSHEIGHTBOX_H

#include <QTimer>

#include "BasicHeightBox.h"

class GpsHeightBox : public BasicHeightBox
{
public:
    GpsHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // GPSHEIGHTBOX_H
