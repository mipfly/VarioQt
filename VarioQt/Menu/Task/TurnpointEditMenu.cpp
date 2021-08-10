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

#include "TurnpointEditMenu.h"

#include "WaypointSelectMenu.h"
#include "GoalTypeMenu.h"

#include "UnitsUtils/UnitManager.h"
#include "Ui/NumericInputDecimal.h"
#include "Ui/Warning.h"
#include "Ui/ChooseInput.h"
#include "MenuDialog.h"

enum
{
    TurnpointEditMenuWPCaption,
    TurnpointEditMenuWP,
    TurnpointEditMenuGoalCaption,
    TurnpointEditMenuGoal,
    TurnpointEditMenuRadiusLengthCaption,
    TurnpointEditMenuRadiusLength,
    TurnpointEditMenuAdd,
    TurnpointEditMenuSetSSS,
    TurnpointEditMenuSetESS,
    TurnpointEditMenuDelete,
    TurnpointEditMenuBack
};

TurnpointEditMenu::TurnpointEditMenu(int tpId, MenuListModel *parentMenu, QObject *parent)
    : MenuListModel(parentMenu, parent)
{
    turnpointId = tpId;
    if(tpId >= 0)
    {
        pTask->editedTurnpoint = pTask->getTurnPoints().at(tpId);
    }
}

int TurnpointEditMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 11;
}

const QString TurnpointEditMenu::captionForIndex(int index) const
{
    switch(index) {
    case TurnpointEditMenuWPCaption:
        return QString(tr("-TURN POINT-"));
    case TurnpointEditMenuWP:
        return pTask->editedTurnpoint.getWaypoint().name();
    case TurnpointEditMenuGoalCaption:
        return QString(tr("-GOAL-"));
    case TurnpointEditMenuGoal:
    {
        if(pTask->editedTurnpoint.getGoal() == TurnPoint::GoalType::Line)return QString(tr("Line"));
        if(pTask->editedTurnpoint.getGoal() == TurnPoint::GoalType::CylinterEnter)return QString(tr("Cylinder enter"));
        if(pTask->editedTurnpoint.getGoal() == TurnPoint::GoalType::CylinderExit)return QString(tr("Cylinder exit"));
        return QString();
    }
    case TurnpointEditMenuRadiusLengthCaption:
        return QString(tr("-RADIUS/LENGTH-"));
    case TurnpointEditMenuRadiusLength:
    {
        SystemDistance dist(pTask->editedTurnpoint.getRadiusLengthMeters());
        return QString::number(dist.getValuePrefferedFormat(),'f',3)+" "+dist.getPrefferedFormat();
    }
    case TurnpointEditMenuAdd:
    {
        if(turnpointId < 0)
        {
            return QString(tr("Add"));
        }
        else
        {
            return QString(tr("Save"));
        }
    }
    case TurnpointEditMenuBack:
        return QString(tr("Back"));
    case TurnpointEditMenuSetSSS:
        return QString(tr("Set SSS"));
    case TurnpointEditMenuSetESS:
        return QString(tr("Set ESS"));
    case TurnpointEditMenuDelete:
        return QString(tr("Delete"));
    }
    return QString();
}

void TurnpointEditMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}


MenuListModel::MenuType TurnpointEditMenu::typeForIndex(int index) const
{
    switch (index) {
    case TurnpointEditMenuBack:
        return Back;
        break;
    case TurnpointEditMenuWPCaption:
    case TurnpointEditMenuGoalCaption:
    case TurnpointEditMenuRadiusLengthCaption:
        return Caption;
        break;
    case TurnpointEditMenuAdd:
    case TurnpointEditMenuRadiusLength:
        return Choice;
        break;
    case TurnpointEditMenuSetSSS:
        if(turnpointId >= 0)return Choice;
        else return Caption;
    case TurnpointEditMenuSetESS:
        if(turnpointId >= 0)return Choice;
        else return Caption;
    case TurnpointEditMenuDelete:
        if(turnpointId >= 0)return Choice;
        else return Caption;
    default:
        return List;
        break;
    }
}

void TurnpointEditMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    switch (index) {
    case TurnpointEditMenuRadiusLength:
    {
        NumericInputDecimal *ni = new NumericInputDecimal();
        ni->setDisplayDecimals(3);
        SystemDistance dist(pTask->editedTurnpoint.getRadiusLengthMeters()/1000);
        ni->setValue(dist.getValuePrefferedFormat()*1000);
        ni->setCaption(dist.getPrefferedFormat());
        ni->exec();
        dist.setValuePrefferedFormat(((float)(ni->value()))/1000);
        //limmit cillinder size to 100 km
        if(dist.value()>100)dist.setValue(100);
        pTask->editedTurnpoint.setRadiusLengthMeters(dist.value()*1000);
        delete ni;
        break;
    }

    case TurnpointEditMenuSetSSS:
    {
        pTask->setSSSIndex(turnpointId);
        Warning::showWarning(tr("INFO"),tr("SSS saved"),1);
        break;
    }
    case TurnpointEditMenuSetESS:
    {
        pTask->setESSIndex(turnpointId);
        Warning::showWarning(tr("INFO"),tr("ESS saved"),1);
        break;
    }
    case TurnpointEditMenuAdd:
    {
        if(turnpointId < 0)
        {
            //add new turnpoint
            pTask->addTurnpoint(pTask->editedTurnpoint);
            pTask->editedTurnpoint = TurnPoint();
            emit dataChanged(QModelIndex(),QModelIndex());
            Warning::showWarning(tr("INFO"),tr("TP added"),1);
        }
        else
        {
            pTask->saveTurnpoint(pTask->editedTurnpoint,turnpointId);
            Warning::showWarning(tr("INFO"),tr("TP saved"),1);
        }
        pTask->resetTask();
        pTask->saveMTKFileDefault();
        menuDialog.goBack();
        break;
    }
    case TurnpointEditMenuDelete:
    {
        ChooseInput *ci = new ChooseInput;
        ci->setCaption(tr("CLEAR"));
        ci->setValue(tr("Delete?"));
        ci->setChouse1(tr("Cancel"));
        ci->setChouse3(tr("Delete"));

        ci->exec();

        if(ci->choice()==3)
        {
            pTask->deleteTurnpoint(turnpointId);
            turnpointId = -1;
            pTask->editedTurnpoint = TurnPoint();
            Warning::showWarning(tr("INFO"),tr("TP deleted"),1);
        }

        delete ci;
        emit dataChanged(QModelIndex(),QModelIndex());
    }

    }
}

MenuListModel* TurnpointEditMenu::modelForIndex(int index)
{
    switch(index) {
    case TurnpointEditMenuWP:
        return new WaypointSelectMenu(this);
    case TurnpointEditMenuGoal:
        return new GoalTypeMenu(this);
        break;
    }
    return nullptr;
}

const QString TurnpointEditMenu::descAtIndex(int index) const
{
    switch(index) {
    default:
        return QString();
    }
}
