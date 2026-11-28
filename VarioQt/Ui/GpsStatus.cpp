#include "GpsStatus.h"

#include <QPainter>

#include "Nmea/NmeaParserManager.h"
#include "Ui/Utils/StatusIndicatorColours.h"

GpsStatus::GpsStatus(UiElementDescriptor uiDescriptor,QWidget *parent) : BasicUiElement(parent)
{
    move(uiDescriptor.possition);
    resize(20,20);
    connect(&tick,SIGNAL(timeout()),this,SLOT(timerTick()));
    tick.setInterval(500);
    tick.start();
}

void GpsStatus::paintEvent(QPaintEvent *event)
{
    Q_UNUSED ( event )
    QPainter painter(this);
    // M7D.3: both "no satellites" pictures (no receiver data, no fix) are
    // alerts: red ink on RBW. The state predicates are unchanged.
    if(!NmeaParserManager::instance().gpsDataGood()){
        StatusIndicatorColours::drawBitmap(painter, "resources/bmp/no-gps-conn.bmp", true);
        return;
    }
    if(!NmeaParserManager::instance().gpsSignalGood()){
        if(++showAnimation%2)
        {
            StatusIndicatorColours::drawBitmap(painter, "resources/bmp/no-gps-fix.bmp", true);
        }
    }
    else
    {
        StatusIndicatorColours::drawBitmap(painter, "resources/bmp/gps-fix.bmp", false);
    }
}

void GpsStatus::timerTick()
{
    update();
}
