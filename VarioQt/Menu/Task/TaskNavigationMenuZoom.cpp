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

#include "TaskNavigationMenuZoom.h"
#include "MenuDialog.h"
#include "Ui/TaskPlot.h"
#include "Ui/TrianglePlot.h"

enum
{
    TaskNavigationMenuZoomIn,
    TaskNavigationMenuZoomOut,
    TaskNavigationMenuZoomToExtent,
    TaskNavigationMenuZoomBack
};

TaskNavigationMenuZoom::TaskNavigationMenuZoom(BasicUiElement *el, MenuListModel *parentMenu, QObject *parent)
    : MenuListModel(parentMenu, parent)
{
    mUiElement = el;
}

int TaskNavigationMenuZoom::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 4;
}

const QString TaskNavigationMenuZoom::captionForIndex(int index) const
{
    switch(index) {
    case TaskNavigationMenuZoomIn:
        return QString(tr("Zoom In"));
    case TaskNavigationMenuZoomOut:
        return QString(tr("Zoom Out"));
    case TaskNavigationMenuZoomToExtent:
        return QString(tr("Zoom to Fit"));
    case TaskNavigationMenuZoomBack:
        return QString(tr("Back"));
    default:
        return QString();
    }
}

void TaskNavigationMenuZoom::before(MenuDialog &menuDialog)
{
    menuDialog.move(0,252);
}

MenuListModel::MenuType TaskNavigationMenuZoom::typeForIndex(int index) const
{
    switch(index) {
    case TaskNavigationMenuZoomBack:
        return Back;
        break;
    default:
        return Choice;
    }
}

void TaskNavigationMenuZoom::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )

    switch (index) {
    case TaskNavigationMenuZoomIn:
    {
        if(mUiElement->objectName()=="TaskPlot")
            static_cast<TaskPlot*>(mUiElement)->zoomIn();
        if(mUiElement->objectName()=="TrianglePlot")
            static_cast<TrianglePlot*>(mUiElement)->zoomIn();
        break;
    }
    case TaskNavigationMenuZoomOut:
    {
        if(mUiElement->objectName()=="TaskPlot")
            static_cast<TaskPlot*>(mUiElement)->zoomOut();
        if(mUiElement->objectName()=="TrianglePlot")
            static_cast<TrianglePlot*>(mUiElement)->zoomOut();
        break;
    }
    case TaskNavigationMenuZoomToExtent:
    {
        if(mUiElement->objectName()=="TaskPlot")
            static_cast<TaskPlot*>(mUiElement)->zoomToExtent();
        if(mUiElement->objectName()=="TrianglePlot")
            static_cast<TrianglePlot*>(mUiElement)->zoomToExtent();
        break;
    }
    default:
        break;
    }

}

MenuListModel* TaskNavigationMenuZoom::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString TaskNavigationMenuZoom::descAtIndex(int index) const
{
    Q_UNUSED ( index )
    return QString();
}
