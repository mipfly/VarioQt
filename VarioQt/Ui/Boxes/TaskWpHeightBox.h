#ifndef TASKWPHEIGHTBOX_H
#define TASKWPHEIGHTBOX_H

#include <QTimer>

#include "BasicHeightBox.h"

class TaskWpHeightBox : public BasicHeightBox
{
public:
    TaskWpHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // GPSHEIGHTBOX_H
