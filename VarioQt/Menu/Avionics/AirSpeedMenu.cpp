#include "AirSpeedMenu.h"
#include "Avionics/AircraftManager.h"
#include "Ui/NumericInput.h"

AirSpeedMenu::AirSpeedMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int AirSpeedMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 4;
}

const QString AirSpeedMenu::captionForIndex(int index) const
{
    switch (index) {
    case PressureCompensation:
        return QString(tr("Presure comp - ")) +
                QString::number(AircraftManager::instance().aircraft.airSpeed.pressureCoefficient());
    case TotalEnergyCompensation:
        return QString(tr("TEC comp - ")) +
                QString::number(AircraftManager::instance().aircraft.airSpeed.tecCoefficient());
    case AverageNum:
        return QString(tr("TAS average - ")) +
                QString::number(AircraftManager::instance().aircraft.airSpeed.tasAverageNum());
    case MenuBack:
        return QString(tr("Back"));
    default:
        break;
    }
    return QString();
}

MenuListModel::MenuType AirSpeedMenu::typeForIndex(int index) const
{
    switch (index) {
    case PressureCompensation:
    case TotalEnergyCompensation:
    case AverageNum:
        return Choice;
    case MenuBack:
        return Back;
    default:
        break;
    }
    return List;
}

void AirSpeedMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void AirSpeedMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )

    switch (index) {
    case PressureCompensation:
    {
        NumericInput *ni = new NumericInput;
        ni->setValue(AircraftManager::instance().aircraft.airSpeed.pressureCoefficient());
        ni->setStep(1);
        ni->setMax(200);
        ni->setMin(50);
        ni->setPrecision(0);
        ni->setCaption(tr("Pressure Coef."));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        AircraftManager::instance().aircraft.airSpeed.setPressureCoefficient(ni->value());
        delete ni;
        break;
    }
    case TotalEnergyCompensation:
    {
        NumericInput *ni = new NumericInput;
        ni->setValue(AircraftManager::instance().aircraft.airSpeed.tecCoefficient());
        ni->setStep(1);
        ni->setMax(200);
        ni->setMin(0);
        ni->setPrecision(0);
        ni->setCaption(tr("TEC Coef."));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        AircraftManager::instance().aircraft.airSpeed.setTecCoefficient(ni->value());
        delete ni;
        break;
    }
    case AverageNum:
    {
        NumericInput *ni = new NumericInput;
        ni->setValue(AircraftManager::instance().aircraft.airSpeed.tasAverageNum());
        ni->setStep(1);
        ni->setMax(100);
        ni->setMin(2);
        ni->setPrecision(0);
        ni->setCaption(tr("TAS Avg."));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        AircraftManager::instance().aircraft.airSpeed.setTasAverageNum(ni->value());
        delete ni;
        break;
    }
    default:
        break;
    }
}

MenuListModel *AirSpeedMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString AirSpeedMenu::descAtIndex(int index) const
{
    switch (index) {
    case PressureCompensation:
        return QString(tr("Set the precentage of dinamic pressure compensation to correct from probe deviation"));
    case TotalEnergyCompensation:
        return QString(tr("Set the ammount of total energy compensation to be applyed form change in speed"));
    case AverageNum:
        return QString(tr("Set the number of samples used for the TAS average"));
    default:
        break;
    }
    return QString();
}
