#include "AvionicsMenu.h"
#include "AlgorithmsMenu.h"
#include "AirSpeedMenu.h"
#include "PpgMenu.h"

#include "Application/ApplicationManager.h"

AvionicsMenu::AvionicsMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{

}

int AvionicsMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 6;
}

const QString AvionicsMenu::captionForIndex(int index) const
{
    switch (index) {
    case AirSpeed:
        return QString(tr("Air speed"));
    case Algorithms:
        return QString(tr("Algorithms"));
    case Ppg:
        return QString(tr("Ppg"));
    case RawNmeaLog:
        return ApplicationManager::instance().loggingSettings.rawNmeaLog()
               ? QString(tr("NMEA log On"))
               : QString(tr("NMEA log Off"));
    case BatteryLog:
        return ApplicationManager::instance().loggingSettings.batteryLog()
               ? QString(tr("Batt log On"))
               : QString(tr("Batt log Off"));
    case MenuBack:
        return QString(tr("Back"));
        break;
    default:
        return QString();
        break;
    }
}

MenuListModel::MenuType AvionicsMenu::typeForIndex(int index) const
{
    if(index == MenuBack)return Back;
    if(index == RawNmeaLog || index == BatteryLog)return Choice;
    return List;
}

void AvionicsMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void AvionicsMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    LoggingSettings &s = ApplicationManager::instance().loggingSettings;
    switch (index) {
    case RawNmeaLog:
        s.setRawNmeaLog(!s.rawNmeaLog());
        emit dataChanged(this->index(index, 0), this->index(index, 0), {Qt::DisplayRole});
        break;
    case BatteryLog:
        s.setBatteryLog(!s.batteryLog());
        emit dataChanged(this->index(index, 0), this->index(index, 0), {Qt::DisplayRole});
        break;
    default:
        break;
    }
}

MenuListModel *AvionicsMenu::modelForIndex(int index)
{
    switch (index) {
    case AirSpeed:
        return new AirSpeedMenu(this);
    case Algorithms:
        return new AlgorithmsMenu(this);
    case Ppg:
        return new PpgMenu(this);
        break;
    default:
        return nullptr;
        break;
    }
    return nullptr;
}

const QString AvionicsMenu::descAtIndex(int index) const
{
    switch (index) {
    // Kept short on purpose: the description box is 198x150 px, and at menu font
    // 19 anything much longer than this scrolls instead of fitting — before the
    // translations, which run longer still.
    case RawNmeaLog:
        return QString(tr("Log all NMEA to raw.log. WARNING: heavy SD card writes. Debug only."));
    case BatteryLog:
        return QString(tr("Log battery voltage to raw.bat. WARNING: heavy SD card writes. Grows until deleted."));
    default:
        return QString();
        break;
    }
}
