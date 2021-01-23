#include "GpsStatus.h"

#include <QPainter>

#include "Nmea/NmeaParserManager.h"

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
    if(!NmeaParserManager::instance().gpsDataGood()){
        QPixmap image("resources/bmp/no-gps-conn.bmp");
        painter.drawPixmap(QPoint(0,0),image);
        return;
    }
    if(!NmeaParserManager::instance().gpsSignalGood()){
        if(++showAnimation%2)
        {
            QPixmap image("resources/bmp/no-gps-fix.bmp");
            painter.drawPixmap(QPoint(0,0),image);
        }
    }
    else
    {
        QPixmap image("resources/bmp/gps-fix.bmp");
        painter.drawPixmap(QPoint(0,0),image);
    }
}

void GpsStatus::timerTick()
{
    update();
}
