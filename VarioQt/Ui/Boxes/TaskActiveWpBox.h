#ifndef TASKACTIVEWPBOX_H
#define TASKACTIVEWPBOX_H

#include "../MagicBox.h"

#include <QTimer>

#include "Ui/Utils/UiElementDescriptor.h"

class TaskActiveWpBox : public MagicBox
{
public:
    explicit TaskActiveWpBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();

signals:

public slots:
};

#endif // TASKACTIVEWPBOX_H
