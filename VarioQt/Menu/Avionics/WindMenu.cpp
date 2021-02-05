#include "WindMenu.h"
#include "Avionics/WindManager.h"
#include "Ui/NumericInput.h"

WindMenu::WindMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int WindMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 9;
}

const QString WindMenu::captionForIndex(int index) const
{
    switch(index) {
    case NumReadingsCaption:
        return QString(tr("Num. Readings"));
    case NumReadings:
    {
        return QString::number(WindManager::instance().numReadings());
    }
    case NumAverageCaption:
        return QString(tr("Num. Average"));
    case NumAverage:
    {
        return QString::number(WindManager::instance().numAverage());
    }
    case DataSpreadCaption:
        return QString(tr("Data Spread"));
    case DataSpread:
        return QString::number(WindManager::instance().dataSpread());
    case RmsErrorCaption:
        return QString(tr("RMS Error"));
    case RmsError:
        return QString::number(WindManager::instance().getRmsError(),'f',1);
    case MenuBack:
        return QString(tr("Back"));
    default:
        return QString("");
    }
}

MenuListModel::MenuType WindMenu::typeForIndex(int index) const
{
    switch (index) {
    case NumReadingsCaption:
    case NumAverageCaption:
    case DataSpreadCaption:
    case RmsErrorCaption:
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

void WindMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void WindMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    switch (index) {
    case NumReadings:
    {
        NumericInput *ni = new NumericInput;

        ni->setValue(WindManager::instance().numReadings());
        ni->setStep(5);
        ni->setMax(1500);
        ni->setMin(10);
        ni->setPrecision(0);
        ni->setCaption(tr("Num Readings"));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        WindManager::instance().setNumReadings(ni->value());
        delete ni;
        break;
    }
    case NumAverage:
    {
        NumericInput *ni = new NumericInput;

        ni->setValue(WindManager::instance().numAverage());
        ni->setStep(1);
        ni->setMax(30);
        ni->setMin(2);
        ni->setPrecision(0);
        ni->setCaption(tr("Num Avg."));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        WindManager::instance().setNumAverage(ni->value());
        delete ni;
        break;
    }
    case DataSpread:
    {
        NumericInput *ni = new NumericInput;

        ni->setValue(WindManager::instance().dataSpread());
        ni->setStep(1);
        ni->setMax(150);
        ni->setMin(10);
        ni->setPrecision(0);
        ni->setCaption(tr("Data spreed."));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        WindManager::instance().setDataSpread(ni->value());
        delete ni;
        break;
    }
    case RmsError:
    {
        NumericInput *ni = new NumericInput;

        ni->setValue(WindManager::instance().getRmsError());
        ni->setStep(0.1);
        ni->setMax(5);
        ni->setMin(3);
        ni->setPrecision(1);
        ni->setCaption(tr("RMS Err."));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        WindManager::instance().setRmsError(ni->value());
        delete ni;
        break;
    }
    default:
        break;
    }
    emit dataChanged(QModelIndex(),QModelIndex());
}

MenuListModel *WindMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString WindMenu::descAtIndex(int index) const
{
    switch(index) {
    case NumReadings:
        return QString(tr("Set number of readings to for wind algorithm"));
    case NumAverage:
        return QString(tr("Set average number of readings for wind algorithm"));
    case DataSpread:
        return QString(tr("Set data spread for wind algorithm"));
    case RmsError:
        return QString(tr("Set RMS error for wind algorithm"));
    default:
        return QString();
    }
}
