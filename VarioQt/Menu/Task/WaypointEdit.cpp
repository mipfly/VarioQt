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

#include "WaypointEdit.h"
#include "TaskMenu.h"
#include "NavigationWaypoint/TaskManager.h"
#include "UnitsUtils/UnitManager.h"
#include "Ui/CoordInput.h"
#include "Ui/TextInput.h"
#include "Ui/NumericInputDecimal.h"
#include "Ui/Warning.h"
#include "MenuDialog.h"
#include "Avionics/AircraftManager.h"

enum
{
    WaypointEditMenuLatCaption,
    WaypointEditMenuLat,
    WaypointEditMenuLonCaption,
    WaypointEditMenuLon,
    WaypointEditMenuLocal,
    WaypointEditMenuNameCaption,
    WaypointEditMenuName,
    WaypointEditMenuDescCaption,
    WaypointEditMenuDesc,
    WaypointEditMenuHeightCaption,
    WaypointEditMenuHeight,
    WaypointEditMenuSaveAdd,
    WaypointEditMenuDelete,
    WaypointEditMenuBack
};

WaypointEditMenu::WaypointEditMenu(int waypointId, MenuListModel *parentMenu, QObject *parent)
    : MenuListModel(parentMenu, parent)
{
    _waypointId = waypointId;
    wpm = &TaskManager::instance().waypointManager;
    if(_waypointId >=0 )
    {
        if(_waypointId<wpm->waypoints.count())
        {
            waypoint = wpm->waypoints.at(_waypointId);
        }
        else
        {
            _waypointId = -1;
        }
    }
}

int WaypointEditMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 14;
}

const QString WaypointEditMenu::captionForIndex(int index) const
{
    switch(index) {
    case WaypointEditMenuLatCaption:
        return QString(tr("-LATITUDE-"));
    case WaypointEditMenuLonCaption:
        return QString(tr("-LONGITUDE-"));
    case WaypointEditMenuNameCaption:
        return QString(tr("-NAME-"));
    case WaypointEditMenuDescCaption:
        return QString(tr("-DESC-"));
    case WaypointEditMenuHeightCaption:
        return QString(tr("-HEIGHT-"));
    case WaypointEditMenuSaveAdd:
    {
        if(_waypointId == -1)
            return QString(tr("Add"));
        else
            return QString(tr("Save"));
    }
    case WaypointEditMenuDelete:
        return QString(tr("Delete"));

    case WaypointEditMenuBack:
        return QString(tr("Back"));

    case WaypointEditMenuLocal:
        return QString(tr("Get from GPS"));

    case WaypointEditMenuLat:
        return waypoint.coordonate().getLatStr();

    case WaypointEditMenuLon:
        return waypoint.coordonate().getLonStr();

    case WaypointEditMenuName:
        return waypoint.name();

    case WaypointEditMenuDesc:
        return waypoint.description();

    case WaypointEditMenuHeight:
    {
        SystemHeight height(waypoint.height());
        return QString::number(height.getValuePrefferedFormat(),'f',0)+" "+height.getPrefferedFormat();
    }
    }

    return QString("");
}

void WaypointEditMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}


MenuListModel::MenuType WaypointEditMenu::typeForIndex(int index) const
{
    switch (index) {
    case WaypointEditMenuBack:
        return Back;
        break;
    case WaypointEditMenuLatCaption:
    case WaypointEditMenuLonCaption:
    case WaypointEditMenuNameCaption:
    case WaypointEditMenuHeightCaption:
        return Caption;
        break;

    case WaypointEditMenuDelete:
    {
        if(_waypointId < 0)
            return Caption;
        else
            return Choice;
    }

    default:
        return Choice;
        break;
    }
}

void WaypointEditMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    switch (index) {
    case WaypointEditMenuLocal:
    {
        waypoint.setCoordonate(AircraftManager::instance().aircraft.coord());
        break;
    }
    case WaypointEditMenuLat:
    {
        CoordInput * ci = new CoordInput();
        ci->setType(CoordInput::LAT);
        ci->setValue(waypoint.coordonate().getLat().toDouble());
        ci->exec();
        waypoint.setCoordonate(Coord(ci->value(),waypoint.coordonate().getLon()));
        delete ci;
        break;
    }
    case WaypointEditMenuLon:
    {
        CoordInput * ci = new CoordInput();
        ci->setType(CoordInput::LON);
        ci->setValue(waypoint.coordonate().getLon().toDouble());
        ci->exec();
        waypoint.setCoordonate(Coord(waypoint.coordonate().getLat(),ci->value()));
        delete ci;
        break;
    }
    case WaypointEditMenuName:
    {
        TextInput *ti = new TextInput;
        ti->setValue(waypoint.name());
        ti->setMixt();
        ti->exec();

        waypoint.setName(ti->value());
        delete ti;
        break;
    }
    case WaypointEditMenuDesc:
    {
        TextInput *ti = new TextInput;
        ti->setValue(waypoint.description());
        ti->setMixt();
        ti->exec();

        waypoint.setDescription(ti->value());
        delete ti;
        break;
    }
    case WaypointEditMenuHeight:
    {
        NumericInputDecimal *ni = new NumericInputDecimal;
        SystemHeight height(waypoint.height());
        ni->setValue(height.getValuePrefferedFormat());
        ni->setCaption(tr("Height")+" "+height.getPrefferedFormat());
        ni->exec();

        height.setValuePrefferedFormat(ni->value());
        waypoint.setHeight(height.value());
        delete ni;
        break;
    }
    case WaypointEditMenuSaveAdd:
    {
        if(_waypointId < 0)
        {
            //we have to add a new waypoint
            if(waypoint.isValid())
            {
                wpm->waypoints.append(waypoint);
                Warning::showWarning(tr("INFO"),tr("WP added"),1);
                waypoint.reset();
            }
            else
            {
                Warning::showWarning(tr("INFO"),tr("WP invalid"),1);
            }
        }
        else
        {
            wpm->waypoints[_waypointId] = waypoint;
            Warning::showWarning(tr("INFO"),tr("WP updated"),1);
        }
        break;
    }
    case WaypointEditMenuDelete:
    {
        wpm->waypoints.removeAt(_waypointId);
        _waypointId = -1;
        menuDialog.goBack();
        break;
    }
    }
    emit dataChanged(QModelIndex(),QModelIndex());
}

MenuListModel* WaypointEditMenu::modelForIndex(int index)
{
    switch(index) {

    break;
    }
    return nullptr;
}

const QString WaypointEditMenu::descAtIndex(int index) const
{
    switch(index) {
    default:
        return QString();
    }
}
