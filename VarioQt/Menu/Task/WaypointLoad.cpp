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

#include "WaypointLoad.h"

#include <QDir>
#include "NavigationWaypoint/WaypointFilePolicy.h"

#include "NavigationWaypoint/TaskManager.h"
#include "Ui/ChooseInput.h"
#include "Ui/Warning.h"
#include "MenuDialog.h"

enum
{
    WaypointMenuLoadBack
};

WaypointLoad::WaypointLoad(MenuListModel *parentMenu, QObject *parent)
    : MenuListModel(parentMenu, parent)
{
    wpm = &TaskManager::instance().waypointManager;

    QDir dir(WaypointManager::getWaypoitPath());

    const auto entries = dir.entryList(QDir::NoDotAndDotDot | QDir::Files, QDir::Name);
    for (const QString &name : entries)
        if (!WaypointFilePolicy::isProtectedTarget(WaypointManager::getWaypoitPath(), name))
            filenames.append(name);
}

int WaypointLoad::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 1 + filenames.count();
}

const QString WaypointLoad::captionForIndex(int index) const
{
    switch(index) {
    case WaypointMenuLoadBack:
        return QString(tr("Back"));
    }
    if(index > WaypointMenuLoadBack && index < rowCount(QModelIndex()))
    {
        return filenames.at(index-(WaypointMenuLoadBack+1));
    }
    return QString();
}

void WaypointLoad::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}


MenuListModel::MenuType WaypointLoad::typeForIndex(int index) const
{
    switch (index) {
    case WaypointMenuLoadBack:
        return Back;
        break;

    default:
        return Choice;
        break;
    }
}

void WaypointLoad::execAtIndex(int index, MenuDialog &menuDialog)
{
    if (index <= WaypointMenuLoadBack || index >= rowCount(QModelIndex())) return;
    const QString filename = filenames.at(index - (WaypointMenuLoadBack + 1));
    if (WaypointFilePolicy::isProtectedTarget(WaypointManager::getWaypoitPath(), filename)) {
        Warning::showWarning(tr("ERROR"), tr("Protected takeoff catalogue"), 1);
        return;
    }
    {
        ChooseInput *ci = new ChooseInput;
        ci->setCaption(tr("FILE"));
        ci->setValue(tr("Action?"));
        ci->setChouse1(tr("Remove"));
        ci->setChouse2(tr("Cancel"));
        ci->setChouse3(tr("Load"));

        ci->exec();

        int selected = ci->choice();
        delete ci;

        if(selected == 3)
        {
            WptLoadResult wptLoadResult = wpm->loadWPsFromFile(filename);

            switch (wptLoadResult) {
                case eWPTLOAD_UNKNOWN:
                    Warning::showWarning(tr("ERROR"),tr("Error"),1);
                    break;
                case eWPTLOAD_OK:
                    Warning::showWarning(tr("INFO"),tr("WPT loaded"),1);
                    break;
                case eWPTLOAD_FAIL:
                    Warning::showWarning(tr("ERROR"),tr("Load failed"),1);
                    break;
                case eWPTLOAD_PARTIALOK:
                    Warning::showWarning(tr("INFO"),tr("Not all wpt loaded"),1);
                    break;
                case eWPTUNSUPPORTEDFORMAT:
                    Warning::showWarning(tr("ERROR"),tr("Unsupported format"),1);
                    break;
                case eWPTLOAD_FORMATUNKOWN:
                    Warning::showWarning(tr("ERROR"),tr("Unknown format"),1);
                    break;
                default:
                    Warning::showWarning(tr("ERROR"),tr("Unhandled state"),1);
            }

            menuDialog.goBack();
        }
        if(selected == 1)
        {
            if (wpm->remove(filename)) {
                beginRemoveRows(QModelIndex(), index, index);
                filenames.removeAt(index - (WaypointMenuLoadBack + 1));
                endRemoveRows();
                Warning::showWarning(tr("INFO"),tr("WPT removed"),1);
            } else {
                Warning::showWarning(tr("ERROR"),tr("Remove failed"),1);
            }
        }
    }
}

MenuListModel* WaypointLoad::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString WaypointLoad::descAtIndex(int index) const
{
    Q_UNUSED ( index )
    return QString();
}
