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

#ifndef ALTITUDEPLOT_H
#define ALTITUDEPLOT_H

#include <QWidget>
#include <QTimer>

#include "BasicUiElement.h"
#include "Utils/UiElementDescriptor.h"

class AltitudePlot : public BasicUiElement
{
    Q_OBJECT
public:
    explicit AltitudePlot(UiElementDescriptor uiDescriptor,QWidget *parent);

protected:
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;
    void timerEvent(QTimerEvent *event) Q_DECL_OVERRIDE;

private:
    int mMaxPoints = 900;
    QTimer mTimerRedraw;
    UiElementDescriptor mUiDescriptor;
};

#endif // BATTERY_H
