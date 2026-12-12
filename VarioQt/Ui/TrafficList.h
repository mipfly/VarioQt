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

#ifndef TRAFFICLIST_H
#define TRAFFICLIST_H

#include <QTimer>

#include "Ui/BasicUiElement.h"
#include "Ui/Utils/UiElementDescriptor.h"

/* Every ADS-L and FANET target the vario board hears, two lines each, for
   checking the radio link (e.g. a range test):

     A 3F12AB  Mihai                 1.24 km
     -97 dBm  snr 6   3 s     max 1.52 km  n 84

   A = ADS-L, F = FANET; a unit sending both shows up once per protocol,
   since each has its own address. Distance is from our own GPS position
   ("--" without a fix); "max" is the farthest a packet was heard from, and
   n the packets heard, both since the target appeared (FanetPlusManager
   forgets it 2 minutes after its last packet). The age turns red past
   10 s on the colour panel. Layout: <ui type="TrafficList" .../>. */
class TrafficList : public BasicUiElement
{
public:
    TrafficList(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;
    QTimer mUpdateTimer;
};

#endif // TRAFFICLIST_H
