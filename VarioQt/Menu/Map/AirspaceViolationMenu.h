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

#ifndef AIRSPACEVIOLATIONMENU_H
#define AIRSPACEVIOLATIONMENU_H

#include "MenuListModel.h"
#include "Threads/AirspaceThread.h"

/* The airspace button menu: lists the airspaces currently in violation.
   Scrolling a row shows its full description (class, floor -> ceiling) in the
   description box; selecting a row ignores that specific airspace so it stops
   raising warnings — the fix for e.g. a country-wide class A. */
class AirspaceViolationMenu : public MenuListModel
{
    Q_OBJECT
public:
    AirspaceViolationMenu(MenuListModel *parentMenu = nullptr, QObject *parent = Q_NULLPTR);

    int rowCount(const QModelIndex &parent) const Q_DECL_OVERRIDE;
    MenuType typeForIndex(int index) const Q_DECL_OVERRIDE;
    void before(MenuDialog &menuDialog) Q_DECL_OVERRIDE;
    void execAtIndex(int index, MenuDialog &menuDialog) Q_DECL_OVERRIDE;
    MenuListModel *modelForIndex(int index) Q_DECL_OVERRIDE;
    const QString descAtIndex(int index) const Q_DECL_OVERRIDE;

protected:
    const QString captionForIndex(int index) const Q_DECL_OVERRIDE;

private:
    // Index of the trailing "Back" row (== number of listed rows above it).
    int backIndex() const;

    void refreshEvaluation();

    AirSpaceThread::Evaluation::State mState = AirSpaceThread::Evaluation::State::Unavailable;
    QList<AirspaceViolation> mViolations;
};

#endif // AIRSPACEVIOLATIONMENU_H
