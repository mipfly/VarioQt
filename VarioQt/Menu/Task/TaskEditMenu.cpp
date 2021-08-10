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

#include "TaskEditMenu.h"

#include "TaskTypeMenu.h"
#include "TimeGatesMenu.h"
#include "TurnpointMenu.h"

#include "Ui/TimeInput.h"
#include "Ui/Warning.h"
#include "Ui/ChooseInput.h"

enum
{
    TaskEditMenuTypeCaption,
    TaskEditMenuType,
    TaskEditMenuSSSOpenCaption,
    TaskEditMenuSSSOpen,
    TaskEditMenuDeadlineCaption,
    TaskEditMenuDeadline,
    TaskEditMenuGates,
    TaskEditMenuTurnPoints,
    TaskEditMenuPrepare,
    TaskEditMenuClear,
    TaskEditMenuBack
};

TaskEditMenu::TaskEditMenu(MenuListModel *parentMenu, QObject *parent)
    : MenuListModel(parentMenu, parent)
{

}

int TaskEditMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 11;
}

const QString TaskEditMenu::captionForIndex(int index) const
{
    switch(index) {
    case TaskEditMenuTypeCaption:
        return QString(tr("-TASK TYPE-"));
    case TaskEditMenuType:
    {
        if(pTask->getTaskType() == Task::ElapsedTime)return QString(tr("Elapsed time"));
        if(pTask->getTaskType() == Task::Race)return QString(tr("Race"));
        if(pTask->getTaskType() == Task::TimeGates)return QString(tr("Time gates"));
        return QString();
    }
    case TaskEditMenuSSSOpenCaption:
        return QString(tr("-SSS OPEN-"));
    case TaskEditMenuSSSOpen:
        return pTask->getSSSTime().toString("hh:mm:ss");
    case TaskEditMenuDeadlineCaption:
        return QString(tr("-TASK DEADLINE-"));
    case TaskEditMenuDeadline:
        return pTask->getTaskDeadline().toString("hh:mm:ss");
    case TaskEditMenuGates:
        return QString(tr("Time gates"));
    case TaskEditMenuTurnPoints:
        return QString(tr("Turn points"));
    case TaskEditMenuPrepare:
        return QString(tr("Save/Prepare/Reset"));
    case TaskEditMenuClear:
        return QString(tr("Clear"));
    case TaskEditMenuBack:
        return QString(tr("Back"));
    default:
        return QString();
    }
}

void TaskEditMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}


MenuListModel::MenuType TaskEditMenu::typeForIndex(int index) const
{
    switch (index) {
    case TaskEditMenuBack:
        return Back;
        break;
    case TaskEditMenuDeadlineCaption:
    case TaskEditMenuSSSOpenCaption:
    case TaskEditMenuTypeCaption:
        return Caption;
        break;
    case TaskEditMenuDeadline:
    case TaskEditMenuSSSOpen:
    case TaskEditMenuPrepare:
    case TaskEditMenuClear:
        return Choice;
        break;
    default:
        return List;
        break;
    }
}

void TaskEditMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    switch (index) {
    case TaskEditMenuSSSOpen:
    {
        TimeInput *ti = new TimeInput;
        ti->setTime(pTask->getSSSTime());
        ti->exec();
        pTask->setSSSTime(ti->time());
        delete ti;
        emit dataChanged(QModelIndex(), QModelIndex());
        break;
    }
    case TaskEditMenuDeadline:
    {
        TimeInput *ti = new TimeInput;
        ti->setTime(pTask->getTaskDeadline());
        ti->exec();
        pTask->setTaskDeadline(ti->time());
        delete ti;
        emit dataChanged(QModelIndex(), QModelIndex());
        break;
    }
    case TaskEditMenuPrepare:
    {
        pTask->resetTask();
        pTask->saveMTKFileDefault();
        Warning::showWarning(tr("INFO"),tr("Task prepared"));
        break;
    }
    case TaskEditMenuClear:
    {
        ChooseInput *ci = new ChooseInput;
        ci->setCaption(tr("CLEAR"));
        ci->setValue(tr("Delete?"));
        ci->setChouse1(tr("Cancel"));
        ci->setChouse3(tr("Delete"));

        ci->exec();

        if(ci->choice() == 3)pTask->clear();
        emit dataChanged(QModelIndex(),QModelIndex());
        delete ci;
        break;
    }
    }
}

MenuListModel* TaskEditMenu::modelForIndex(int index)
{
    switch(index) {
    case TaskEditMenuType:
        return new TaskTypeMenu(this);
    case TaskEditMenuGates:
        return new TimeGatesMenu(this);
    case TaskEditMenuTurnPoints:
        return new TurnpointMenu(this);
    default:
        return nullptr;
    }
}

const QString TaskEditMenu::descAtIndex(int index) const
{
    switch(index) {
    case TaskEditMenuType:
        return QString(tr("Select competition rules for the task"));
    case TaskEditMenuSSSOpen:
        return QString(tr("Choose the opening time for the task. If this is a Time Gate competition this will also be the first time gate"));
    case TaskEditMenuDeadline:
        return QString(tr("This is the time until you can score competition points"));
    case TaskEditMenuGates:
        return QString(tr("If this is a Time Gate competition you can add new Time Gates here"));
    case TaskEditMenuTurnPoints:
        return QString(tr("Add/Edit turnpoints"));
    case TaskEditMenuPrepare:
        return QString(tr("Prepare task to be flown. This action is also done automatically at takeoff"));
    case TaskEditMenuClear:
        return QString(tr("Clear task"));
    default:
        return QString();
    }
}
