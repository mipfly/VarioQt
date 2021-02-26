#include "UnitInputMenu.h"
#include "UnitsUtils/UnitManager.h"
#include "Ui/ChooseInput.h"

UnitInputMenu::UnitInputMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int UnitInputMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 6;
}

const QString UnitInputMenu::captionForIndex(int index) const
{
    switch(index) {
    case Speed:
        return QString(tr("Speed") + " " + SystemSpeed::prefferedUnit());
    case VerticalSpeed:
        return QString(tr("VSpeed") + " " + SystemVerticalSpeed::prefferedUnit());
    case MenuDistance:
        return QString(tr("Dist.") + " " + SystemDistance::prefferedUnit());
    case MenuHeight:
        return QString(tr("Height") + " " + SystemHeight::prefferedUnit());
    case MenuCoord:
    {
        if(SystemCoord::prefferedUnit()==SystemCoord::Decimal)
            return QString(tr("Coord") + " Decimal");
        else
            return QString(tr("Coord") + " DMS");
    }
    case MenuBack:
        return QString(tr("Back"));
    default:
        return QString();
    }
}

MenuListModel::MenuType UnitInputMenu::typeForIndex(int index) const
{
    if (index == MenuBack) {
        return Back;
    }
    return Choice;
}

void UnitInputMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void UnitInputMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    switch(index) {
    case Speed:
    {
        ChooseInput *ci = new ChooseInput;
        ci->setCaption(tr("Speed"));
        ci->setValue(tr("Unit"));
        QStringList speedUnits = SystemSpeed::unitList();
        ci->setChouse1(speedUnits[0]);
        ci->setChouse2(speedUnits[1]);
        ci->setChouse3(speedUnits[2]);
        ci->exec();
        SystemSpeed::setPrefferedUnit(speedUnits[ci->choice()-1]);
        break;
    }
    case VerticalSpeed:
    {
        ChooseInput *ci = new ChooseInput;
        ci->setCaption(tr("VSpeed"));
        ci->setValue(tr("Unit"));
        QStringList speedUnits = SystemVerticalSpeed::unitList();
        ci->setChouse1(speedUnits[0]);
        ci->setChouse3(speedUnits[1]);
        ci->exec();
        if(ci->choice()==1)SystemVerticalSpeed::setPrefferedUnit(speedUnits[0]);
        if(ci->choice()==3)SystemVerticalSpeed::setPrefferedUnit(speedUnits[1]);
        break;
    }
    case MenuDistance:
    {
        ChooseInput *ci = new ChooseInput;
        ci->setCaption(tr("Distance"));
        ci->setValue(tr("Unit"));
        QStringList speedUnits = SystemDistance::unitList();
        ci->setChouse1(speedUnits[0]);
        ci->setChouse3(speedUnits[1]);
        ci->exec();
        if(ci->choice()==1)SystemDistance::setPrefferedUnit(speedUnits[0]);
        if(ci->choice()==3)SystemDistance::setPrefferedUnit(speedUnits[1]);
        break;
    }
    case MenuHeight:
    {
        ChooseInput *ci = new ChooseInput;
        ci->setCaption(tr("Height"));
        ci->setValue(tr("Unit"));
        QStringList speedUnits = SystemHeight::unitList();
        ci->setChouse1(speedUnits[0]);
        ci->setChouse3(speedUnits[1]);
        ci->exec();
        if(ci->choice()==1)SystemHeight::setPrefferedUnit(speedUnits[0]);
        if(ci->choice()==3)SystemHeight::setPrefferedUnit(speedUnits[1]);
        break;
    }
    case MenuCoord:
    {
        ChooseInput *ci = new ChooseInput;
        ci->setCaption(tr("Coordonate"));
        ci->setValue(tr("Unit"));
        QStringList coordUnits = SystemCoord::unitList();
        ci->setChouse1(coordUnits[0]);
        ci->setChouse3(coordUnits[1]);
        ci->exec();
        if(ci->choice()==1)SystemCoord::setPrefferedUnit(SystemCoord::Decimal);
        if(ci->choice()==3)SystemCoord::setPrefferedUnit(SystemCoord::DMS);
        break;
    }
    }
}

MenuListModel *UnitInputMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString UnitInputMenu::descAtIndex(int index) const
{
    if(index!=MenuBack)return QString("Set the preffered unit for this measure");
    return QString();
}
