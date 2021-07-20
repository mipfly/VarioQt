#include "PpgMenu.h"

#include "Avionics/PpgManager.h"

#include "Ui/NumericInput.h"

PpgMenu::PpgMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int PpgMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 5 + PpgManager::instance().ppg.capacitiveFuel.marksCount();
}

const QString PpgMenu::captionForIndex(int index) const
{
    if(index == 0)
    {
        return QString(tr("Max RPM - "))
                + QString::number(PpgManager::instance().maxRpm());
    }
    if(index == 1)
    {
        return QString(tr("--Calibration--"));
    }
    if(index < PpgManager::instance().ppg.capacitiveFuel.marksCount() + 2)
    {
        return QString(tr("Mark - ")) + QString::number(index - 2);
    }
    int markOffset = PpgManager::instance().ppg.capacitiveFuel.marksCount();
    if(index == markOffset + DeleteOffset)
    {
        return QString(tr("Delete"));
    }
    if(index == markOffset + AddOffset)
    {
        return QString(tr("Add"));
    }
    if(index == markOffset + MenuBackOffset)
    {
        return QString(tr("Back"));
    }

    return QString();
}

MenuListModel::MenuType PpgMenu::typeForIndex(int index) const
{
    if(index == CalibrationCaption)
    {
        return Caption;
    }
    int markOffset = PpgManager::instance().ppg.capacitiveFuel.marksCount();
    if(index == markOffset + MenuBackOffset)return Back;
    return Choice;
}

void PpgMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void PpgMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    if(index == MaxRpm)
    {
        NumericInput *ni = new NumericInput;

        ni->setValue(PpgManager::instance().maxRpm());
        ni->setStep(500);
        ni->setMax(15000);
        ni->setMin(1000);
        ni->setPrecision(0);
        ni->setCaption(tr("RPM"));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        PpgManager::instance().setMaxRpm(ni->value());
        delete ni;
    }
    int markOffset = PpgManager::instance().ppg.capacitiveFuel.marksCount();
    if(index == markOffset + DeleteOffset)
    {
        PpgManager::instance().ppg.capacitiveFuel.removeLastMark();
    }
    if(index == markOffset + AddOffset)
    {
        PpgManager::instance().ppg.capacitiveFuel.addMark();
    }
    emit dataChanged(QModelIndex(),QModelIndex());
}

MenuListModel *PpgMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString PpgMenu::descAtIndex(int index) const
{
    if(index == 0)
    {
        return QString(tr("Max RPM for PPG dial"));
    }
    if(index == 1)
    {
        return QString(tr("--Calibration--"));
    }
    if(index < PpgManager::instance().ppg.capacitiveFuel.marksCount() + 2)
    {
        QString ret = tr("Mark - ") + QString::number(index - 2) +" - liters";
        ret += "\n";
        ret += PpgManager::instance().ppg.capacitiveFuel.markTextAt(index - 2);
        return ret;
    }
    int markOffset = PpgManager::instance().ppg.capacitiveFuel.marksCount();
    if(index == markOffset + DeleteOffset)
    {
        return QString(tr("Delete last fuel mark"));
    }
    if(index == markOffset + AddOffset)
    {
        return QString(tr("Add fuel mark at current level. Increments are in 1 liters values. First mark has to be done with empty tank"));
    }
    return QString();
}
