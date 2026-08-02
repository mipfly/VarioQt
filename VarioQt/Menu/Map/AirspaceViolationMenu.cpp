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

#include "AirspaceViolationMenu.h"

#include "Airspace/AirspaceManager.h"
#include "Menu/Map/AirspaceListMenu.h"
#include "Ui/ChooseInput.h"
#include "Ui/Warning.h"

/* Layout of the quick airspace menu:
     0  All airspaces        (submenu)
     1  Ignored (N)          (submenu)
     2  "Violated" caption
     3.. violated airspaces  (or a "None" caption when there are none)
     n  Back
*/
enum
{
    RowAll = 0,
    RowIgnored,
    RowViolatedCaption,
    RowFirstViolated
};

AirspaceViolationMenu::AirspaceViolationMenu(MenuListModel *parentMenu, QObject *parent)
    : MenuListModel(parentMenu, parent),
      mViolations(AirspaceManager::instance().airspaceThread.violatedAirspaces())
{
}

int AirspaceViolationMenu::backIndex() const
{
    // One row per violation, or a single "None" caption when there are none.
    const int shown = mViolations.isEmpty() ? 1 : mViolations.count();
    return RowFirstViolated + shown;
}

int AirspaceViolationMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return backIndex() + 1;
}

const QString AirspaceViolationMenu::captionForIndex(int index) const
{
    if (index == backIndex())
        return QString(tr("Back"));

    switch (index) {
    case RowAll:
        return QString(tr("All airspaces"));
    case RowIgnored:
        return QString(tr("Ignored (%1)"))
                .arg(AirspaceManager::instance().airspaceThread.ignoredAirspaces().count());
    case RowViolatedCaption:
        return QString(tr("- Violated -"));
    }

    if (mViolations.isEmpty())
        return QString(tr("None"));

    return mViolations[index - RowFirstViolated].name;
}

MenuListModel::MenuType AirspaceViolationMenu::typeForIndex(int index) const
{
    if (index == backIndex())
        return Back;

    switch (index) {
    case RowAll:
    case RowIgnored:
        return List;             // open a submenu
    case RowViolatedCaption:
        return Caption;          // section header, not selectable
    }

    if (mViolations.isEmpty())
        return Caption;          // "None"
    return Choice;               // a violated airspace — select to ignore
}

void AirspaceViolationMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

const QString AirspaceViolationMenu::descAtIndex(int index) const
{
    if (index == backIndex())
        return QString(tr("Back"));

    switch (index) {
    case RowAll:
        return QString(tr("Every airspace in the active files. Select one to ignore it"));
    case RowIgnored:
        return QString(tr("Airspaces you are ignoring. Select one to restore it"));
    case RowViolatedCaption:
        return QString(tr("Airspaces you are currently inside"));
    }

    if (mViolations.isEmpty())
        return QString(tr("Not inside any airspace"));

    const AirspaceViolation &v = mViolations[index - RowFirstViolated];
    return v.name + "\n" + v.description + "\n" + v.file;
}

MenuListModel *AirspaceViolationMenu::modelForIndex(int index)
{
    switch (index) {
    case RowAll:
        return new AirspaceListMenu(AirspaceListMenu::AllAirspaces, this);
    case RowIgnored:
        return new AirspaceListMenu(AirspaceListMenu::IgnoredAirspaces, this);
    default:
        return nullptr;
    }
}

void AirspaceViolationMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    if (mViolations.isEmpty() || index < RowFirstViolated)
        return;

    const int v = index - RowFirstViolated;
    if (v >= mViolations.count())
        return;

    const QString file = mViolations[v].file;
    const QString name = mViolations[v].name;

    ChooseInput *ci = new ChooseInput;
    ci->setCaption(tr("Ignore"));
    ci->setValue(name);
    ci->setChouse1(tr("Ignore"));
    ci->setChouse3(tr("Cancel"));
    ci->exec();
    const int choice = ci->choice();
    delete ci;

    if (choice != 1)
        return;

    AirspaceManager::instance().airspaceThread.ignoreAirspace(file, name);

    // Drop it from the on-screen list straight away; the thread stops warning
    // about it from its next cycle.
    mViolations.removeAt(v);
    emit dataChanged(QModelIndex(), QModelIndex());

    Warning::showWarning(tr("Airspace"), tr("Ignored"), 1);
}
