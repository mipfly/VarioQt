#ifndef TASKGOALHEIGHTBOX_H
#define TASKGOALHEIGHTBOX_H

#include <QTimer>

#include "BasicHeightBox.h"

class TaskGoalHeightBox : public BasicHeightBox
{
public:
    TaskGoalHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};

#endif // GPSHEIGHTBOX_H
