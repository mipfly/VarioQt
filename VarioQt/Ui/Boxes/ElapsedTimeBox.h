#ifndef ELAPSEDTIMEBOX_H
#define ELAPSEDTIMEBOX_H


#include <QTimer>
#include "BasicTimeBox.h"

class ElapsedTimeBox: public BasicTimeBox
{
    QTimer mRefreshTimer;
public:
    ElapsedTimeBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);
private slots:
    void refreshTimerTick();
};

#endif // ELAPSEDTIMEBOX_H
