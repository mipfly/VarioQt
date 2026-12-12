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

#include "MapScaleIndicator.h"
#include <QPainter>
#include "Utils/PixelStr.h"
#include "Utils/ChamferUtils.h"
#include "Application/ApplicationManager.h"

MapScaleIndicator::MapScaleIndicator(QWidget *parent) : QWidget(parent)
{
    this->parent = parent;
}

void MapScaleIndicator::setTargetWidth(int value)
{
    targetWidth = value;
}

void MapScaleIndicator::paint(int x, int y)
{
    QPainter painter(parent);
    paint(painter, x, y);
}

void MapScaleIndicator::paint(QPainter &painter, int x, int y)
{
    painter.save();
    //scalesInMeters must end with 0 value to mark the end
    int scalesInMeters[] = {100,200,500,1000,2000,5000,10000,20000,50000,0};
    int scalesInTousandOfAMile[] = {100,200,500,1000,2000,5000,10000,20000,50000,0};
    if(unit == "mi")
    {
        //determine scale to be used
        int scale = 1;
        for(int i=0;scalesInTousandOfAMile[i]!=0;i++)
        {
            if((scalesInTousandOfAMile[i] * metersToPixels) / 1.609 <= targetWidth)scale = scalesInTousandOfAMile[i];
        }
        int barWidth = (scale * metersToPixels)/1.609;
        QString scaleStr = QString::number((double)scale / 1000,'f',1) + "mi";
        int strWidth = PixelStr::strWidth(scaleStr,14);

        x = clearOfChamfer(x, y, barWidth+2+strWidth);

        painter.fillRect(x,y,barWidth+2+strWidth,14,Qt::white);
        painter.fillRect(x,y+2,barWidth,10,Qt::black);

        painter.setPen(Qt::black);
        PixelStr::drawStr(x+barWidth+1,y,scaleStr,14,painter);
    }
    else
    {
        //determine scale to be used
        int scale = 1;
        for(int i=0;scalesInMeters[i]!=0;i++)
        {
            if(scalesInMeters[i] * metersToPixels <= targetWidth)scale = scalesInMeters[i];
        }
        int barWidth = scale * metersToPixels;
        QString scaleStr = QString::number((double)scale / 1000,'f',1) + "km";
        int strWidth = PixelStr::strWidth(scaleStr,14);

        x = clearOfChamfer(x, y, barWidth+2+strWidth);

        painter.fillRect(x,y,barWidth+2+strWidth,14,Qt::white);
        painter.fillRect(x,y+2,barWidth,10,Qt::black);

        painter.setPen(Qt::black);
        PixelStr::drawStr(x+barWidth+1,y,scaleStr,14,painter);
    }
    painter.restore();
}

void MapScaleIndicator::setMetersToPixels(float value)
{
    metersToPixels = value;
}

QString MapScaleIndicator::getUnit() const
{
    return unit;
}

void MapScaleIndicator::setUnit(const QString &value)
{
    unit = value;
}

/* The case has both of its top corners cut at 45 degrees. In portrait those are
   the top of the canvas, but in landscape the canvas is turned a quarter turn
   and they land on its left edge -- bottom-left included, which is exactly
   where the scale bar sits. Anything drawn under the cut is simply not on the
   glass, so the bar is moved right until it clears the diagonal. If that would
   push its right end past the widget, it is pulled back instead: better to
   shorten the clearance than to lose the label off the far side. */
int MapScaleIndicator::clearOfChamfer(int x, int y, int totalWidth) const
{
    if (parent == nullptr)
        return x;

    const QVector<LocalChamfer> chamfers =
            ChamferUtils::computeLocalChamfers(parent->pos().x(), parent->pos().y(),
                                               parent->width(), parent->height(),
                                               ApplicationManager::instance().landscapeMode());
    if (chamfers.isEmpty())
        return x;

    int adjusted = qMax(x, ChamferUtils::minLeftX(chamfers, y, 14, parent->height()));

    if (adjusted + totalWidth > parent->width())
        adjusted = qMax(0, parent->width() - totalWidth);

    return adjusted;
}
