#include "AirspaceOptionsMenu.h"
#include "UnitsUtils/UnitManager.h"
#include "Airspace/AirspaceManager.h"
#include "Ui/NumericInput.h"

AirspaceOptionsMenu::AirspaceOptionsMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int AirspaceOptionsMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 6;
}

const QString AirspaceOptionsMenu::captionForIndex(int index) const
{
    switch (index) {
    case VNear:
    {
        SystemHeight distance = AirspaceManager::instance().airspaceThread.getVerticalWarningMeters();
        return QString(tr("V.Near-"))+
                QString::number(distance.getValuePrefferedFormat(),'f',1)+
                " "+
                distance.getPrefferedFormat();
    }
    case HNear:
    {
        SystemHeight distance = AirspaceManager::instance().airspaceThread.getNear();
        return QString(tr("H.Near-"))+
                QString::number(distance.getValuePrefferedFormat(),'f',1)+
                " "+
                distance.getPrefferedFormat();
    }
    case HVeryNear:
    {
        SystemHeight distance = AirspaceManager::instance().airspaceThread.getVeryNear();
        return QString(tr("H.Very Near-"))+
                QString::number(distance.getValuePrefferedFormat(),'f',1)+
                " "+
                distance.getPrefferedFormat();
    }
    case IgnoreOver:
    {
        SystemHeight height(AirspaceManager::instance().airspaceThread.getDrawHLimit());
        float airspaceIgnoreLimitPreffered = height.getValuePrefferedFormat();
        return QString("Ignore A.S. Over-")+QString::number(airspaceIgnoreLimitPreffered,'f',0)+" "+SystemHeight::prefferedUnit();
    }
    case FrontUp:
    {
        if(AirspaceManager::instance().airspaceThread.getAirspaceFrontUp())
            return QString(tr("Airspace Front-Up - On"));
        else
            return QString(tr("Airspace Front-Up - Off"));
    }
    case MenuBack:
        return QString(tr("Back"));

    default:
        break;
    }
    return QString();
}

MenuListModel::MenuType AirspaceOptionsMenu::typeForIndex(int index) const
{
    if(index == MenuBack)return Back;
    return Choice;
}

void AirspaceOptionsMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void AirspaceOptionsMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )

    switch (index) {
    case VNear:
    {
        NumericInput *ni = new NumericInput;
        SystemHeight distance(AirspaceManager::instance().airspaceThread.getVerticalWarningMeters());
        ni->setValue(distance.getValuePrefferedFormat());
        if(distance.getPrefferedFormat() == "m")
        {
            ni->setStep(10);
            ni->setMax(1000);
        }
        else
        {
            ni->setStep(10);
            ni->setMax(3000);
        }
        ni->setMin(0);
        ni->setCaption(tr("Vertical warning")+" "+distance.getPrefferedFormat());

        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        distance.setValuePrefferedFormat(ni->value());
        AirspaceManager::instance().airspaceThread.setVerticalWarningMeters(distance.value());
        delete ni;
    }
        break;
    case HNear:
    {
        NumericInput *ni = new NumericInput;
        SystemHeight distance(AirspaceManager::instance().airspaceThread.getNear());
        ni->setValue(distance.getValuePrefferedFormat());
        if(distance.getPrefferedFormat() == "m")
        {
            ni->setStep(10);
            ni->setMax(1000);
        }
        else
        {
            ni->setStep(10);
            ni->setMax(3000);
        }
        ni->setMin(0);
        ni->setCaption(tr("Near warning")+" "+distance.getPrefferedFormat());
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        distance.setValuePrefferedFormat(ni->value());
        AirspaceManager::instance().airspaceThread.setNear(distance.value());
        delete ni;
    }
        break;
    case HVeryNear:
    {
        NumericInput *ni = new NumericInput;
        SystemHeight distance(AirspaceManager::instance().airspaceThread.getVeryNear());
        ni->setValue(distance.getValuePrefferedFormat());
        if(distance.getPrefferedFormat() == "m")
        {
            ni->setStep(10);
            ni->setMax(1000);
        }
        else
        {
            ni->setStep(10);
            ni->setMax(3000);
        }
        ni->setMin(0);
        ni->setCaption(tr("Very near warning"));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        distance.setValuePrefferedFormat(ni->value());
        AirspaceManager::instance().airspaceThread.setVeryNear(distance.value());
        delete ni;
        break;
    }
    case IgnoreOver:
    {
        NumericInput *ni = new NumericInput;
        SystemHeight height(AirspaceManager::instance().airspaceThread.getDrawHLimit());
        ni->setValue(height.getValuePrefferedFormat());
        ni->setStep(100);
        ni->setMax(30000);
        ni->setPrecision(0);
        ni->setCaption(tr("Ignore over") +" " + height.getPrefferedFormat());
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        height.setValuePrefferedFormat(ni->value());
        AirspaceManager::instance().airspaceThread.setDrawHLimit(height.value());
        delete ni;
        break;
    }
    case FrontUp:
    {
        bool frontUp = AirspaceManager::instance().airspaceThread.getAirspaceFrontUp();
        if(frontUp == true)AirspaceManager::instance().airspaceThread.setAirspaceFrontUp(false);
        else AirspaceManager::instance().airspaceThread.setAirspaceFrontUp(true);
        emit dataChanged(QModelIndex(), QModelIndex());
        break;
    }

    default:
        break;
    }
}

MenuListModel *AirspaceOptionsMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString AirspaceOptionsMenu::descAtIndex(int index) const
{
    switch(index) {
    case VNear:
        return QString(tr("Set vertical separation to airspace for warning"));
    case HNear:
        return QString(tr("Set horizontal separation to airspace for NEAR warning"));
    case HVeryNear:
        return QString(tr("Set horizontal separation to airspace for VERY NEAR warning"));
    case IgnoreOver:
        return QString(tr("Set superior limmit for airspace display. Note that the automatic airspace infrigement algorithm will still consider the hidden airspaces"));
    case FrontUp:
        return QString(tr("Toggle airspace plotting. If disables the map will always display with the N to the top. If enabled the map will rotate to display the pront position on the top of the map"));
    default:
        return QString();
    }
}
