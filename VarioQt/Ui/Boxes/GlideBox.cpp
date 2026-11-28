#include "GlideBox.h"

#include <QString>
#include <QTimer>

#include "Avionics/GlideManager.h"

GlideBox::GlideBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr) : MagicBox(uiDescriptor,parent)
{
    enableNumericTypography();
    watchFlightSourceInvalidation();
    connect(&mRefreshTimer,&QTimer::timeout,this,&GlideBox::refreshTimerTick);
    mRefreshTimer.start(500);
    refreshTimerTick();
}

void GlideBox::refreshTimerTick()
{
    if (!(GlideManager::instance().available())) { setValue("--"); return; }
    float glide = GlideManager::instance().glide();
    if(glide < 100 && glide > 0) {
        setNumericState(glide);
        setValue(QString::number(glide,'f',1));
    }
    else setValue("--");
}
