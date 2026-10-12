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

#include "WaypointMenu.h"

#include "WaypointEdit.h"
#include "WaypointLoad.h"
#include "NavigationWaypoint/WaypointFilePolicy.h"

#include "NavigationWaypoint/TaskManager.h"
#include "Ui/ChooseInput.h"
#include "Ui/TextInput.h"
#include "Ui/Warning.h"
#include "UnitsUtils/UnitManager.h"

enum
{
    WaypointMenuAdd,
    WaypointMenuClear,
    WaypointMenuSave,
    WaypointMenuLoad,
    WaypointMenuBack
};

WaypointMenu::WaypointMenu(MenuListModel *parentMenu, QObject *parent)
    : MenuListModel(parentMenu, parent)
{
    wpm = &TaskManager::instance().waypointManager;
}

int WaypointMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 5 + wpm->waypoints.count();
}

const QString WaypointMenu::captionForIndex(int index) const
{
    switch(index) {
    case WaypointMenuAdd:
        return QString(tr("Add WP"));
    case WaypointMenuClear:
        return QString(tr("Clear all WPs"));
    case WaypointMenuSave:
        return QString(tr("Save WP list"));
    case WaypointMenuLoad:
        return QString(tr("Load WP list"));
    case WaypointMenuBack:
        return QString(tr("Back"));
    }
    if(index>WaypointMenuBack)
    {
        return wpm->waypoints.at(index-(WaypointMenuBack+1)).name();
    }

    return QString();
}

void WaypointMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}


MenuListModel::MenuType WaypointMenu::typeForIndex(int index) const
{
    switch (index) {
    case WaypointMenuBack:
        return Back;
        break;
    case WaypointMenuClear:
        return Choice;
        break;
    case WaypointMenuSave:
        return Choice;
        break;

    default:
        return List;
        break;
    }
}

void WaypointMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    switch (index) {
    case WaypointMenuClear:
    {
        ChooseInput *ci = new ChooseInput;
        ci->setCaption(tr("CLEAR"));
        ci->setValue(tr("Delete?"));
        ci->setChouse1(tr("Cancel"));
        ci->setChouse3(tr("Delete"));

        ci->exec();
        if(ci->choice() == 3 && !wpm->clearDefaultWPs())
            Warning::showWarning(tr("ERROR"),tr("Clear failed"));
        dataChanged(QModelIndex(), QModelIndex());
        delete ci;
        break;
    }
    case WaypointMenuSave:
    {
        TextInput *ti = new TextInput;
        ti->setMixt();
        ti->exec();
        QString fileName = ti->value();
        delete ti;

        WaypointManager *pWaypointMgr = &TaskManager::instance().waypointManager;

        fileName += ".wpt"; // Check the actual destination, including existing aliases.
        if (WaypointFilePolicy::isProtectedTarget(WaypointManager::getWaypoitPath(), fileName)) {
            Warning::showWarning(tr("ERROR"), tr("Protected takeoff catalogue"));
            break;
        }
        bool save = true;

        if(pWaypointMgr->waypointFileExists(fileName))
        {
            save = false;
            ChooseInput *ci = new ChooseInput;
            ci->setCaption(tr("FILE EXISTS"));
            ci->setValue(tr("Replace?"));
            ci->setChouse1(tr("Cancel"));
            ci->setChouse3(tr("Replace"));

            ci->exec();
            if(ci->choice() == 3)save = true;
            delete ci;
        }

        if(save)
        {
            if (pWaypointMgr->saveWPsToFile(fileName))
                Warning::showWarning(tr("INFO"),tr("File saved"));
            else
                Warning::showWarning(tr("ERROR"),tr("File not saved"));
        }
        else
        {
            Warning::showWarning(tr("ERROR"),tr("File not saved"));
        }

        break;
    }
    }
}

MenuListModel* WaypointMenu::modelForIndex(int index)
{
    switch(index) {
    case WaypointMenuAdd:
        return new WaypointEditMenu(-1,this);
        break;
    case WaypointMenuLoad:
        return new WaypointLoad(this);
        break;
    }

    if(index>WaypointMenuBack)
    {
        return new WaypointEditMenu(index-(WaypointMenuBack+1),this);
    }
    return nullptr;
}

const QString WaypointMenu::descAtIndex(int index) const
{
    switch(index) {
    }
    if(index>WaypointMenuBack)
    {
        QString ret;
        ret += wpm->waypoints.at(index-(WaypointMenuBack+1)).name()+"\n";
        ret += tr("Lat")+" "+wpm->waypoints.at(index-(WaypointMenuBack+1)).coordonate().getLatStr()+"\n";
        ret += tr("Lon")+" "+wpm->waypoints.at(index-(WaypointMenuBack+1)).coordonate().getLonStr()+"\n";
        SystemHeight height(wpm->waypoints.at(index-(WaypointMenuBack+1)).height());
        ret += "Height "+QString::number(height.getValuePrefferedFormat(),'f',0)+height.getPrefferedFormat()+"\n";
        ret += "["+wpm->waypoints.at(index-(WaypointMenuBack+1)).description()+"]";
        return ret;
    }
    return QString();
}
