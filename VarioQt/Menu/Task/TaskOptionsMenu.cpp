#include "TaskOptionsMenu.h"
#include "NavigationUtils/Coord.h"
#include "Application/UserData.h"
#include "Ui/TextInput.h"

TaskOptionsMenu::TaskOptionsMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int TaskOptionsMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 4;
}

const QString TaskOptionsMenu::captionForIndex(int index) const
{
    switch (index) {
    case PilotNameCaption:
        return QString(tr("-Pilot Name-"));
    case PilotName:
        return UserData::name();
    case DistanceMode:
    {
        QString ret = tr("Dist. mode - ");
        if(Coord::globalDistanceMethod() == CoordDistanceMethod::WGS84)ret+="WGS84";
        else ret+="FAI Sphere";
        return ret;
    }
    case MenuBack:
        return QString(tr("Back"));
    default:
        return QString();
        break;
    }
}

MenuListModel::MenuType TaskOptionsMenu::typeForIndex(int index) const
{
    switch (index) {
    case PilotNameCaption:
        return Caption;
    case PilotName:
    case DistanceMode:
        return Choice;
    case MenuBack:
        return Back;
    default:
        break;
    }
    return Back;
}

void TaskOptionsMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void TaskOptionsMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    switch (index) {
    case PilotName:
    {
        TextInput *ti = new TextInput;
        ti->setValue(UserData::name());
        ti->setMixt();
        ti->exec();

        UserData::setName(ti->value());
        delete ti;
        break;
    }
    case DistanceMode:
    {
        if(Coord::globalDistanceMethod() == CoordDistanceMethod::WGS84)
            Coord::setGlobalDistanceMethod(CoordDistanceMethod::FAICircle);
        else
            Coord::setGlobalDistanceMethod(CoordDistanceMethod::WGS84);
        break;
    }
    default:
        break;
    }
    emit dataChanged(QModelIndex(),QModelIndex());
}

MenuListModel *TaskOptionsMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString TaskOptionsMenu::descAtIndex(int index) const
{
    Q_UNUSED ( index )
    return QString();
}
