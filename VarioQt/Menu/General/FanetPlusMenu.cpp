#include "FanetPlusMenu.h"
#include "Hardware/HardwareManager.h"
#include "DataSources/FanetPlusManager.h"
#include "Ui/Warning.h"
#include "Ui/TextInput.h"

FanetPlusMenu::FanetPlusMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{
    connect(&HardwareManager::instance(), &HardwareManager::radioStatusUpdated,
            this, &FanetPlusMenu::updateData);
    connect(&mRefresh, &QTimer::timeout, this, &FanetPlusMenu::updateData);
    mRefresh.start(5000);
}

int FanetPlusMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return MenuBack + 1;
}

const QString FanetPlusMenu::captionForIndex(int index) const
{
    switch (index) {
    case RadioStatus:
        return HardwareManager::instance().radioPresent()
                ? QString(tr("Radio: present"))
                : QString(tr("Radio: not detected"));
    case AdslTransmit:
        return tr("ADS-L TX - ") + switchText(HardwareManager::instance().adslTransmit(),
                          HardwareManager::instance().boardAdslTransmit());
    case FanetTransmit:
        return tr("FANET TX - ") + switchText(HardwareManager::instance().fanetTransmit(),
                          HardwareManager::instance().boardFanetTransmit());
    case Receive:
        return tr("FANET RX - ") + switchText(HardwareManager::instance().radioReceive(),
                                              HardwareManager::instance().boardReceive());
    case FanetName:
    {
        const QString name = HardwareManager::instance().fanetName();
        return tr("Name: ") + (name.isEmpty() ? tr("(none)") : name);
    }
    case About:
        return QString(tr("About"));
    case MenuBack:
        return QString(tr("Back"));
    default:
        break;
    }
    return QString();
}

/* The setting, plus what the radio says it is running when the two differ:
   right after a toggle until its acknowledgement, or when the board did not
   take the command. */
QString FanetPlusMenu::switchText(bool wanted, bool onBoard) const
{
    const QString text = wanted ? tr("On") : tr("Off");
    const HardwareManager &hw = HardwareManager::instance();
    if(hw.radioPresent() && hw.radioReportsSwitches() && wanted != onBoard)
        return text + tr(" (radio: %1)").arg(onBoard ? tr("On") : tr("Off"));
    return text;
}

void FanetPlusMenu::updateData()
{
    emit dataChanged(QModelIndex(),QModelIndex());
}

MenuListModel::MenuType FanetPlusMenu::typeForIndex(int index) const
{
    if(index == MenuBack)return Back;
    if(index == RadioStatus)return Caption;
    return Choice;
}

void FanetPlusMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    switch (index) {
    case AdslTransmit:
        HardwareManager::instance().setAdslTransmit(
                    !HardwareManager::instance().adslTransmit());
        break;
    case FanetTransmit:
        HardwareManager::instance().setFanetTransmit(
                    !HardwareManager::instance().fanetTransmit());
        break;
    case Receive:
        HardwareManager::instance().setRadioReceive(
                    !HardwareManager::instance().radioReceive());
        break;
    case FanetName:
    {
        TextInput *ti = new TextInput;
        ti->setCaption(tr("FANET name"));
        ti->setValue(HardwareManager::instance().fanetName());
        ti->setMixt();
        ti->exec();
        if(ti->accepted())
            HardwareManager::instance().setFanetName(ti->value());
        delete ti;
        break;
    }
    default:
        break;
    }
    emit dataChanged(QModelIndex(),QModelIndex());
}

/* What a pilot wants to know: whether the radio is there and what this unit
   is called on air -- the address others see it under. */
QString FanetPlusMenu::aboutText() const
{
    QString ret;
    HardwareManager &hw = HardwareManager::instance();

    // $PFNT,I,<addr>,<name_set>,<rx_ok>,<rx_crc>,<tx_track>,<tx_name>,<neighbors>,<airtime>
    const QString st = hw.fanetStatus();
    const QStringList f = st.left(st.lastIndexOf('*')).split(",");
    if(f.count() >= 10)
    {
        ret += tr("ID: %1\n").arg(f.at(2));
        ret += f.at(3) == "1" ? tr("Pilot name sent\n") : tr("No pilot name set\n");
        ret += tr("FANET neighbours: %1\n").arg(f.at(8));
        ret += tr("Airtime: %1 %\n").arg(f.at(9).toInt() / 100.0, 0, 'f', 2);
    }
    else
    {
        ret += tr("No status from the radio yet\n");
    }
    ret += tr("Targets: %1\n").arg(FanetPlusManager::instance().trackedCrafts().count());
    if(hw.radioPresent() && !hw.radioReportsSwitches())
        ret += tr("Radio firmware too old for the TX/RX switches\n");
    return ret;
}

const QString FanetPlusMenu::descAtIndex(int index) const
{
    switch (index) {
    case RadioStatus:
        return QString(tr("ADS-L and FANET radio on the vario board."));
    case AdslTransmit:
        return QString(tr("Send this unit's position over ADS-L, once a second."));
    case FanetTransmit:
        return QString(tr("Send this unit's position and pilot name over FANET."));
    case Receive:
        return QString(tr("Receive FANET traffic. ADS-L is only sent, not received."));
    case FanetName:
        return QString(tr("Name other pilots see over FANET, max 32 characters."));
    case About:
        return aboutText();
    default:
        break;
    }
    return QString();
}
