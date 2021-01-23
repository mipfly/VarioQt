#include "BnepStatus.h"

#include <QPainter>

#include "Connectivity/NetStatsManager.h"

BnepStatus::BnepStatus(UiElementDescriptor uiDescriptor,QWidget *parent) : BasicUiElement(parent)
{
    move(uiDescriptor.possition);
    resize(20,20);
    connect(&tick,SIGNAL(timeout()),this,SLOT(timerTick()));
    tick.setInterval(500);
    tick.start();
}

void BnepStatus::paintEvent(QPaintEvent *event)
{
    Q_UNUSED ( event )
    QPainter painter(this);
    if(NetStatsManager::instance().netStats.stats() == NetStats::connectionStatus::NoConnection){
        QPixmap image("resources/bmp/BNEP-no-conn.bmp");
        painter.drawPixmap(QPoint(0,0),image);
    }
    if(NetStatsManager::instance().netStats.stats() == NetStats::connectionStatus::BNEPConnected){
        if(++showAnimation%2)
        {
            QPixmap image("resources/bmp/BNEP-no-internet.bmp");
            painter.drawPixmap(QPoint(0,0),image);
        }
    }
    if(NetStatsManager::instance().netStats.stats() == NetStats::connectionStatus::InternetConnected){
        QPixmap image("resources/bmp/BNEP-ok.bmp");
        painter.drawPixmap(QPoint(0,0),image);
    }
}

void BnepStatus::timerTick()
{
    update();
}
