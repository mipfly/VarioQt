#include "PilotNameBox.h"

#include <QString>
#include <QTimer>

#include "Application/UserData.h"

PilotNameBox::PilotNameBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr) : MagicBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&PilotNameBox::refreshTimerTick);
    mRefreshTimer.start(5000);
    refreshTimerTick();
}

void PilotNameBox::refreshTimerTick()
{
    setValue(UserData::name());
}
