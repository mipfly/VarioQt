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
    : MenuListModel(parentMenu, parent)
{
    auto &airspace = AirspaceManager::instance().airspaceThread;
    connect(&airspace, &AirSpaceThread::evaluationChanged, this, &AirspaceViolationMenu::refreshEvaluation,
            Qt::QueuedConnection);
    refreshEvaluation();
}

void AirspaceViolationMenu::refreshEvaluation()
{
    const auto result = AirspaceManager::instance().airspaceThread.evaluation();
    if (mState == result.state && mViolations == result.violations)
        return;
    beginResetModel();
    mState = result.state;
    mViolations = result.violations;
    endResetModel();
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
        return mState == AirSpaceThread::Evaluation::State::Unavailable ? tr("Unavailable") : tr("None");

    return mViolations[index - RowFirstViolated].name;
}

MenuListModel::MenuType AirspaceViolationMenu::typeForIndex(int index) const
{
    if (index < 0 || index > backIndex())
        return Caption;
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
    refreshEvaluation();
}

const QString AirspaceViolationMenu::descAtIndex(int index) const
{
    if (index < 0 || index > backIndex())
        return {};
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
        return mState == AirSpaceThread::Evaluation::State::Unavailable
            ? tr("Airspace evaluation unavailable") : tr("Not inside any airspace");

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

    const AirspaceViolation violation = mViolations[v];
    auto &airspace = AirspaceManager::instance().airspaceThread;
    const auto isCurrent = [&] { return airspace.evaluation().violations.contains(violation); };
    if (!isCurrent())
        return;

    ChooseInput *ci = new ChooseInput;
    ci->setCaption(tr("Ignore"));
    ci->setValue(violation.name);
    ci->setChouse1(tr("Ignore"));
    ci->setChouse3(tr("Cancel"));
    ci->exec();
    const int choice = ci->choice();
    delete ci;

    if (choice != 1 || !isCurrent())
        return;

    airspace.ignoreAirspace(violation.file, violation.name);

    // Drop it from the on-screen list straight away; the thread stops warning
    // about it from its next cycle.
    beginResetModel();
    mViolations.removeOne(violation);
    endResetModel();

    Warning::showWarning(tr("Airspace"), tr("Ignored"), 1);
}
