#include "BnepStatus.h"

#include <QPainter>

#include "Connectivity/NetStatsManager.h"
#include "Ui/Utils/StatusIndicatorColours.h"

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
    // M7D.3: only the disconnected picture is an alert (red ink on RBW); a
    // BNEP link without internet stays black. The predicates are unchanged.
    if(NetStatsManager::instance().netStats.stats() == NetStats::connectionStatus::NoConnection){
        StatusIndicatorColours::drawBitmap(painter, "resources/bmp/BNEP-no-conn.bmp", true);
    }
    if(NetStatsManager::instance().netStats.stats() == NetStats::connectionStatus::BNEPConnected){
        if(++showAnimation%2)
        {
            StatusIndicatorColours::drawBitmap(painter, "resources/bmp/BNEP-no-internet.bmp", false);
        }
    }
    if(NetStatsManager::instance().netStats.stats() == NetStats::connectionStatus::InternetConnected){
        StatusIndicatorColours::drawBitmap(painter, "resources/bmp/BNEP-ok.bmp", false);
    }
}

void BnepStatus::timerTick()
{
    update();
}
