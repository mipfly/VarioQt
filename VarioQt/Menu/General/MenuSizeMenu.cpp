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

#include "MenuSizeMenu.h"

#include "Application/ApplicationManager.h"
#include "MenuDialog.h"

MenuSizeMenu::MenuSizeMenu(MenuListModel *parentMenu, QObject *parent)
    : MenuListModel(parentMenu, parent),
      mSizes(ApplicationManager::menuFontSizes())
{
}

int MenuSizeMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return mSizes.count() + 1;
}

const QString MenuSizeMenu::captionForIndex(int index) const
{
    if(index >= mSizes.count())
        return QString(tr("Back"));

    const int size = mSizes[index];

    QString name;
    switch(size)
    {
    case 14: name = tr("Smallest"); break;
    case 15: name = tr("Smaller");  break;
    case 16: name = tr("Small");    break;
    case 18: name = tr("Medium");   break;
    case 19: name = tr("Large");    break;
    default: name = QString::number(size); break;
    }

    // ">" marks the active entry, as in the UI file list.
    if(size == ApplicationManager::menuFontSize())
        return ">" + name;

    return name;
}

MenuListModel::MenuType MenuSizeMenu::typeForIndex(int index) const
{
    if(index >= mSizes.count())
        return Back;
    return Choice;
}

void MenuSizeMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void MenuSizeMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    if(index >= mSizes.count())
        return;

    ApplicationManager::setMenuFontSize(mSizes[index]);

    // Apply it now so the list the user is looking at redraws in the new font.
    menuDialog.applyMenuFont();

    emit dataChanged(QModelIndex(), QModelIndex());

    // The rows just changed height, so put the cursor back on the chosen entry.
    menuDialog.selectIndex(index);
}

MenuListModel *MenuSizeMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString MenuSizeMenu::descAtIndex(int index) const
{
    if(index >= mSizes.count())
        return QString(tr("Back"));

    // Every listed size is a hand-sized bitmap, so all of them are exact.
    return QString(tr("Set menu text to %1 px")).arg(mSizes[index]);
}
