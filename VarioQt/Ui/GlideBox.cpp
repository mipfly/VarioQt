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
    float glide = GlideManager::instance().glide();
    if(glide < 100 && glide > 0)
        setValue(QString::number(glide,'f',1));
    else setValue("--");
}
