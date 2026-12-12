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

#ifndef AIRSPACEPLOT_H
#define AIRSPACEPLOT_H

#include <QWidget>
#include "NavigationUtils/Coord.h"
#include "Airspace/OpenAirParser.h"
#include "Threads/AirspaceThread.h"
#include "BasicUiElement.h"
#include "Demo/DemoFlightHistory.h"
#include "Utils/UiElementDescriptor.h"

class AirSpacePlot : public BasicUiElement
{
    Q_OBJECT
private:
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;
    UiElementDescriptor mUiElementDescriptor;
    Coord mapCenter;
    //double _metersToPixels = 0.005;
    static double _metersToPixels;
    QPointer<DemoFlightHistory> mDemoHistory;
    void paintDemo();
    OpenAirParser *_p = nullptr;
    QString oldAirspaceFile;
    bool gotFocus = false;
    int course;
    QString unit;
    QString display = "none";
    int blinkPostscale = 0;
    void requestRepaint();

    AirSpaceThread *airSpaceThreadP;
    void paintSideView(QPainter &paint, QPainter &paintBlack, bool hasConflict);

    void paintAirspaceSide(int airspaceId, int xMin, int xMax, QPainter &painter, QPainter &painterBlack,
                           bool hasConflict);
    void paintAirspaceLocal(QPainter &painter);
protected:
    void timerEvent(QTimerEvent *event) Q_DECL_OVERRIDE;

public:
    AirSpacePlot(UiElementDescriptor descriptor, QWidget *parent, DemoFlightHistory *history = nullptr);

    QString getUnit() const;
    void setUnit(const QString &value);

    QString getDisplay() const;
    void setDisplay(const QString &value);

public slots:
    void focus();
    void unfocus();
    void shortPress(int btn);
};

#endif // AIRSPACEPLOT_H
