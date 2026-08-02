#include "TermalingDetectMenu.h"

#include "Avionics/TermalingDetectorManager.h"
#include "Application/ApplicationManager.h"
#include "Ui/NumericInput.h"

TermalingDetectMenu::TermalingDetectMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int TermalingDetectMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 11;
}

const QString TermalingDetectMenu::captionForIndex(int index) const
{
    switch(index) {
    case DetectEnabled:
    {
        if(TermalingDetectorManager::instance().termalingActiveDetectEnable())
            return QString(tr("Detect On"));
        else
            return QString(tr("Detect Off"));
    }
    case SaturationCaption:
    {
        return QString(tr("Saturation"));
    }
    case Saturation:
        return QString::number(TermalingDetectorManager::instance().turnIntegralSaturation());
    case DecayCaption:
    {
        return QString(tr("Decay"));
    }
    case Decay:
        return QString::number(TermalingDetectorManager::instance().turnIntegralDecay(),'f',1);
    case ActivateTresholdCaption:
    {
        return QString(tr("Activate Threshold"));
    }
    case ActivateTreshold:
        return QString::number(TermalingDetectorManager::instance().activeateTreshold());
    case DeactivateTresholdCaption:
    {
        return QString(tr("Deactivate Threshold"));
    }
    case DeactivateTreshold:
        return QString::number(TermalingDetectorManager::instance().deactivateTreshold());
    case WindCompensation:
        return ApplicationManager::instance().termalCenteringUiSettings.windCompensation()
               ? QString(tr("Wind comp. On"))
               : QString(tr("Wind comp. Off"));
    case MenuBack:
        return QString(tr("Back"));
    default:
        return QString();
    }
}

MenuListModel::MenuType TermalingDetectMenu::typeForIndex(int index) const
{
    switch (index) {
    case SaturationCaption:
    case DecayCaption:
    case ActivateTresholdCaption:
    case DeactivateTresholdCaption:
        return Caption;
        break;
    default:
        break;
    }

    if (index == MenuBack) {
        return Back;
    }
    return Choice;
}

void TermalingDetectMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void TermalingDetectMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    switch (index) {
    case DetectEnabled:
    {
        if(TermalingDetectorManager::instance().termalingActiveDetectEnable())
        {
            TermalingDetectorManager::instance().setTermalingActiveDetectEnable(false);
        }
        else
        {
            TermalingDetectorManager::instance().setTermalingActiveDetectEnable(true);
        }
        break;
    }
    case Saturation:
    {
        NumericInput *ni = new NumericInput;
        ni->setValue(TermalingDetectorManager::instance().turnIntegralSaturation());
        ni->setStep(10);
        ni->setMax(250);
        ni->setMin(0);
        ni->setPrecision(0);
        ni->setCaption(tr("Saturation"));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        TermalingDetectorManager::instance().setTurnIntegralSaturation(ni->value());
        delete ni;
        break;
    }
    case Decay:
    {
        NumericInput *ni = new NumericInput;
        ni->setValue(TermalingDetectorManager::instance().turnIntegralDecay());
        ni->setStep(0.1);
        ni->setMax(30);
        ni->setMin(0.5);
        ni->setPrecision(1);
        ni->setCaption(tr("Decay"));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        TermalingDetectorManager::instance().setTurnIntegralDecay(ni->value());
        delete ni;
        break;
    }
    case ActivateTreshold:
    {
        NumericInput *ni = new NumericInput;
        ni->setValue(TermalingDetectorManager::instance().activeateTreshold());
        ni->setStep(1);
        ni->setMax(TermalingDetectorManager::instance().turnIntegralSaturation());
        ni->setMin(10);
        ni->setPrecision(0);
        ni->setCaption(tr("Activate th."));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        TermalingDetectorManager::instance().setActiveateTreshold(ni->value());
        delete ni;
        break;
    }
    case DeactivateTreshold:
    {
        NumericInput *ni = new NumericInput;
        ni->setValue(TermalingDetectorManager::instance().deactivateTreshold());
        ni->setStep(1);
        ni->setMin(0);
        ni->setMax(TermalingDetectorManager::instance().activeateTreshold()-10);
        ni->setPrecision(0);
        ni->setCaption(tr("Deactivate th."));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        TermalingDetectorManager::instance().setDeactivateTreshold(ni->value());
        delete ni;
        break;
    }
    case WindCompensation:
    {
        TermalCenteringUiSettings &s = ApplicationManager::instance().termalCenteringUiSettings;
        s.setWindCompensation(!s.windCompensation());
        break;
    }
    default:
        break;
    }
    emit dataChanged(QModelIndex(),QModelIndex());
}

MenuListModel *TermalingDetectMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString TermalingDetectMenu::descAtIndex(int index) const
{
    switch(index) {
    case DetectEnabled:
        return QString(tr("Activate/Deactivate thermaling detector"));
    case Saturation:
        return QString(tr("Saturation value. Used to limmit maximum turn integral to facilitate deactivation. Recommended 150"));
    case Decay:
        return QString(tr("Decay value. Each unit is equivalent to 5 deg/sec decay. Recommended 1"));
    case ActivateTreshold:
        return QString(tr("Threshold that will trigger an activate event. Recommended 80"));
    case DeactivateTreshold:
        return QString(tr("Threshold that will trigger an deactivate event. Recommended 60"));
    case WindCompensation:
        return QString(tr("Compensate the thermal-centering views for wind drift, showing lift in the air-mass frame"));
    default:
        return QString();
    }
}
