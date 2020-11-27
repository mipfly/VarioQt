#ifndef GNDSPEEDBOX_H
#define GNDSPEEDBOX_H

#include "MagicBox.h"

#include <QTimer>

#include "Ui/Utils/UiElementDescriptor.h"

class GndSpeedBox : public MagicBox
{
public:
    explicit GndSpeedBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();

signals:

public slots:
};

#endif // GNDSPEEDBOX_H
