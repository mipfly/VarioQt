#ifndef PILOTNAMEBOX_H
#define PILOTNAMEBOX_H

#include "../MagicBox.h"

#include <QTimer>

#include "Ui/Utils/UiElementDescriptor.h"

class PilotNameBox : public MagicBox
{
public:
    explicit PilotNameBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();

signals:

public slots:
};

#endif // TASKACTIVEWPBOX_H
