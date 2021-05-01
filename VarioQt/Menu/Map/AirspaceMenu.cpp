#include "AirspaceMenu.h"
#include "Application/VarioQSettings.h"
#include "Airspace/AirspaceManager.h"
#include <QDir>

AirspaceMenu::AirspaceMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{
    QDir dir("airspace");
    dir.setFilter(QDir::Files);
    dir.setSorting(QDir::Name);
    mAirspaces = dir.entryList();

    VarioQSettings settings;
    mSelectedAirspaces = settings.value("navigation/Airspaces").toStringList();
}

AirspaceMenu::~AirspaceMenu()
{
    VarioQSettings settings;
    settings.setValue("navigation/Airspaces", QVariant::fromValue(mSelectedAirspaces));
    AirspaceManager::instance().airspaceThread.reset();
}

int AirspaceMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return mAirspaces.count()+1;
}

const QString AirspaceMenu::captionForIndex(int index) const
{
    if(index < mAirspaces.count())
    {
        QString str = mAirspaces[index];
        if(mSelectedAirspaces.indexOf(str)>=0)str=">>"+str;
        str.replace(QString(".txt"), QString(""));
        return str;
    }
    else
        return QString(tr("Back"));
}

MenuListModel::MenuType AirspaceMenu::typeForIndex(int index) const
{
    if (index == mAirspaces.count()) {
        return Back;
    }
    return Choice;
}

void AirspaceMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void AirspaceMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    if(index < mAirspaces.count())
    {
        QString str = mAirspaces[index];
        int airspaceIndex = mSelectedAirspaces.indexOf(str);
        if(airspaceIndex>=0)
        {
            //we have clicked an active airspace
            mSelectedAirspaces.removeAt(airspaceIndex);
        }
        else
        {
            mSelectedAirspaces.append(str);
        }
    }
    emit dataChanged(QModelIndex(), QModelIndex());
}

MenuListModel *AirspaceMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString AirspaceMenu::descAtIndex(int index) const
{
    Q_UNUSED ( index )
    return QString();
}
