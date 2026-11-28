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

#ifndef BATTERY_H
#define BATTERY_H

#include <QWidget>
#include <QTimer>

#include "Hardware/VarioPower.h"
#include "BasicUiElement.h"
#include "Utils/UiElementDescriptor.h"

class Battery : public BasicUiElement
{
    Q_OBJECT
public:
    explicit Battery(UiElementDescriptor uiDescriptor,QWidget *parent);

protected:
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;
    void timerEvent(QTimerEvent *event) Q_DECL_OVERRIDE;

private:
    bool mAfterDemo = false; // after the first DEMO boundary, use only the fresh admitted provider
    QTimer mTimerRedraw;
    int mValue =-1;
    int mPercent = -1;   // last VarioPower reading, unchanged by the paint-time bar offset (M7D.3)
    int mBarAnimationLevel = 0;
    std::string mStatus;

    int newVal;
    std::string newStatus;

    int mUpdateStatusPostscale = 0;

    int mReReadPostscaler = 0;

    VarioPower mPower;
};

#endif // BATTERY_H
