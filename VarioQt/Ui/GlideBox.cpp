#include "GlideBox.h"

#include <QString>
#include <QTimer>

#include "Avionics/GlideManager.h"

GlideBox::GlideBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr) : MagicBox(uiDescriptor,parent)
{
    connect(&mRefreshTimer,&QTimer::timeout,this,&GlideBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void GlideBox::refreshTimerTick()
{
    setValue(QString::number(GlideManager::instance().glide(),'f',1));
}
