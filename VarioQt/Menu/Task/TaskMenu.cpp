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

#include "TaskMenu.h"

#include "MenuListModel.h"
#include "WaypointMenu.h"
#include "TaskEditMenu.h"
#include "TaskImportMenu.h"
#include "TaskOptionsMenu.h"

enum
{
    TaskMenuOptions,
    TaskMenuWaypoints,
    TaskMenuEditTask,
    TaskMenuImportTask,
    TaskMenuTaskInfo,
    TaskMenuBack
};

TaskMenu::TaskMenu(MenuListModel *parentMenu, QObject *parent)
    : MenuListModel(parentMenu, parent)
{

}

int TaskMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 6;
}

const QString TaskMenu::captionForIndex(int index) const
{
    switch(index) {
    case TaskMenuOptions:
        return QString(tr("Options"));
    case TaskMenuWaypoints:
        return QString(tr("Waypoints"));
    case TaskMenuEditTask:
        return QString(tr("Task"));
    case TaskMenuImportTask:
        return QString(tr("Import task"));
    case TaskMenuTaskInfo:
        return QString(tr("Task info"));
    case TaskMenuBack:
        return QString(tr("Back"));
    default:
        return QString();
    }
}

void TaskMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}


MenuListModel::MenuType TaskMenu::typeForIndex(int index) const
{
    switch (index) {
    case TaskMenuBack:
        return Back;
    case TaskMenuTaskInfo:
        return Choice;
    default:
        return List;
        break;
    }
}

void TaskMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    switch (index) {
        case TaskMenuTaskInfo:
#warning "Commented code for TaskStatusPage"
            //VarioQt::instance().getMainUI()->dynamicUI->showPage(DynamicUI::SpecialPages::TaskStatusPage);
            //VarioQt::instance().getMainUI()->gpioLongPressed(Vario::GPIO3);
            break;
        }
}

MenuListModel* TaskMenu::modelForIndex(int index)
{
    switch(index) {
    case TaskMenuOptions:
        return new TaskOptionsMenu(this);
    case TaskMenuWaypoints:
        return new WaypointMenu(this);
    case TaskMenuEditTask:
        return new TaskEditMenu(this);
    case TaskMenuImportTask:
        return new TaskImportMenu(this);
    default:
        return nullptr;
    }
}

const QString TaskMenu::descAtIndex(int index) const
{
    switch(index) {
    case TaskMenuOptions:
        return QString(tr("Set pilot name and other task relates options"));
    case TaskMenuWaypoints:
        return QString(tr("Manage waypoints for tasks"));
    case TaskMenuEditTask:
        return QString(tr("Create/Edit task"));
    case TaskMenuImportTask:
        return QString(tr("Import task"));
  case TaskMenuTaskInfo:
        return QString(tr("Show task info page"));
    default:
        return QString();
    }
}
