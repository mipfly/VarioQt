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

#include "AirspaceListMenu.h"

#include "Airspace/AirspaceManager.h"

AirspaceListMenu::AirspaceListMenu(Mode mode, MenuListModel *parentMenu, QObject *parent)
    : MenuListModel(parentMenu, parent),
      mMode(mode)
{
    reload();
}

void AirspaceListMenu::reload()
{
    AirSpaceThread &t = AirspaceManager::instance().airspaceThread;

    if (mMode == AllAirspaces)
        mItems = t.allAirspaces();
    else
        mItems = t.ignoredAirspaces();
}

int AirspaceListMenu::backIndex() const
{
    return mItems.isEmpty() ? 1 : mItems.count();
}

int AirspaceListMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return backIndex() + 1;
}

const QString AirspaceListMenu::captionForIndex(int index) const
{
    if (index == backIndex())
        return QString(tr("Back"));

    if (mItems.isEmpty())
        return mMode == AllAirspaces ? QString(tr("No airspaces"))
                                     : QString(tr("None ignored"));

    const AirspaceViolation &it = mItems[index];

    // In the full list, mark the airspaces that are currently ignored.
    if (mMode == AllAirspaces
        && AirspaceManager::instance().airspaceThread.isIgnored(it.file, it.name))
        return ">" + it.name;

    return it.name;
}

MenuListModel::MenuType AirspaceListMenu::typeForIndex(int index) const
{
    if (index == backIndex())
        return Back;
    if (mItems.isEmpty())
        return Caption;
    return Choice;
}

void AirspaceListMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

const QString AirspaceListMenu::descAtIndex(int index) const
{
    if (index == backIndex())
        return QString(tr("Back"));
    if (mItems.isEmpty())
        return QString();

    const AirspaceViolation &it = mItems[index];

    if (mMode == AllAirspaces)
        return it.name + "\n" + it.description + "\n" + it.file;

    return it.name + "\n" + it.file + "\n" + tr("Select to restore");
}

void AirspaceListMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    if (mItems.isEmpty() || index >= mItems.count())
        return;

    AirSpaceThread &t = AirspaceManager::instance().airspaceThread;
    const QString file = mItems[index].file;
    const QString name = mItems[index].name;

    if (mMode == AllAirspaces) {
        // Toggle ignore for this entity.
        if (t.isIgnored(file, name))
            t.unignoreAirspace(file, name);
        else
            t.ignoreAirspace(file, name);
    } else {
        // Ignored list: selecting restores the airspace.
        t.unignoreAirspace(file, name);
        mItems.removeAt(index);
    }

    emit dataChanged(QModelIndex(), QModelIndex());
}

MenuListModel *AirspaceListMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}
