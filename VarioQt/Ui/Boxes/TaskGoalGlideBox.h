#ifndef TASKGOALGLIDEBOX_H
#define TASKGOALGLIDEBOX_H

#include "../MagicBox.h"

#include <QTimer>

#include "Ui/Utils/UiElementDescriptor.h"

class TaskGoalGlideBox : public MagicBox
{
public:
    explicit TaskGoalGlideBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();

signals:

public slots:
};

#endif // GLIDEBOX_H
