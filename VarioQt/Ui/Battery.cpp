/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "Ui/Utils/PixelStr.h"
#include "Battery.h"
#include <QPainter>
#include <QtDebug>

#include "Hardware/VarioPower.h"
#include "Hardware/HardwareManager.h"
#include "Avionics/FlightDataRouter.h"
#include "Ui/Utils/StatusIndicatorColours.h"

Battery::Battery(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicUiElement(parent)
{
    move(uiDescriptor.possition);
    resize(24,8);
    auto &router = FlightDataRouter::instance();
    mAfterDemo = router.hasDemoHistory();
    if (!mAfterDemo) {
        mStatus = mPower.GetBatteryStatus();
        mValue = mPower.GetBatteryCapacityPercent();
        mPercent = mValue;
    }
    connect(&router, &FlightDataRouter::sourceResetRequired, this, [this, &router](quint64) {
        if (router.transitionToken().origin == FlightSourceOrigin::Demo) mAfterDemo = true;
        update();
    }, Qt::DirectConnection);
    startTimer(200);
    show();
    repaint();
}


void Battery::paintEvent(QPaintEvent *event) {
    Q_UNUSED ( event )
    QPainter painter(this);
    if (mAfterDemo) {
        // Keep the power-control backend untouched. DEMO never displays sysfs
        // or its retained NMEA shadow; returning LIVE requires fresh GBAT data.
        const auto battery = FlightDataRouter::instance().liveSideEffectsAllowed()
            ? HardwareManager::instance().batterySnapshot() : BatteryProvider::Snapshot();
        // M7D.3: critical level (valid, <= 10 %) in the alert colour on RBW; "?" stays black.
        const bool alert = StatusIndicatorColours::alert(
                StatusIndicatorColours::batteryCritical(battery.percentageValid, battery.percentage));
        const QColor ink = alert ? DisplayColors::alertColor() : QColor(Qt::black);
        painter.setPen(ink);
        painter.drawRect(0,0,width()-3,height()-1);
        if (!battery.percentageValid) PixelStr::drawCentered(rect(), "?", painter, 14);
        else painter.fillRect(1,1,(width()-5)*battery.percentage/100,height()-2,ink);
        return;
    }

    int head = width() - 1 - 2;

    // M7D.3: discharging at a critical reading (<= 10 %) draws the whole
    // icon in the alert colour on RBW; the charging animation stays black.
    const bool charging = mStatus.compare("Charging")==0;
    const bool alert = !charging
            && StatusIndicatorColours::alert(StatusIndicatorColours::batteryCritical(true, mPercent));
    const QColor ink = alert ? DisplayColors::alertColor() : QColor(Qt::black);

    painter.setPen(ink);

    painter.drawRect(0,0, head, height() - 1);
    painter.fillRect(head, 2, 2, 4, ink);

    if(mStatus.compare("Charging")==0)
    {
        //force charging animation for low battery
        if(mValue < 10)mValue = 20;
        mBarAnimationLevel+=3;
        if(mBarAnimationLevel>mValue)mBarAnimationLevel = 0;
        int chargeBar = (mBarAnimationLevel/10)*2;

        painter.fillRect(1,1,chargeBar,7,QColor(Qt::black));
    }
    else
    {
        mValue += 5;
        int chargeBar = (mValue/5);
        painter.fillRect(1,1,chargeBar,7, ink);

    }
}


void Battery::timerEvent(QTimerEvent *event) {
    Q_UNUSED ( event )
    if (mAfterDemo) { update(); return; }
    if(mUpdateStatusPostscale++%10==0)
    {
        newVal = mPower.GetBatteryCapacityPercent();
        newStatus = mPower.GetBatteryStatus();
        mPercent = newVal;
    }

    if ( newVal != mValue || newStatus == "Charging" || newStatus != mStatus) {
        mValue = newVal;
        update();
    }
    mStatus = newStatus;
}
