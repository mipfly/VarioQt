#include "SoundMenu.h"
#include "Sound/SoundManager.h"
#include "Ui/NumericInput.h"
#include "MixerSelectMenu.h"

SoundMenu::SoundMenu(MenuListModel *parentMenu,
                   QObject *parent)
    : MenuListModel(parentMenu, parent)
{}

void SoundMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

int SoundMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 6;
}

const QString SoundMenu::captionForIndex(int index) const
{
    switch (index) {
    case Volume:
    {
        QString ret = tr("Volume");
        ret+="-";
        ret+=QString::number(SoundManager::instance().volumePercentage());
        return ret;
    }
    case Mixer:
        return QString(tr("Mixer"));
    case VolumeAugumentation:
    {
        QString ret = tr("Volume A./kmh");
        ret+="-";
        ret+=QString::number(SoundManager::instance().tasCompensation(),'f',2);
        return ret;
    }
    case SilentOnGround:
    {
        QString ret = tr("Silent On Ground");
        ret+=" ";
        ret+= SoundManager::instance().silentOnGround() ? tr("On") : tr("Off");
        return ret;
    }
    case Square:
    {
        QString ret = tr("Square");
        ret+=" ";
        ret+= SoundManager::instance().square() ? tr("On") : tr("Off");
        return ret;
    }
    case MenuBack:
        return QString(tr("Back"));
    default:
        return QString();
    }
}

MenuListModel::MenuType SoundMenu::typeForIndex(int index) const
{
    switch (index) {
    case Mixer:
        return List;
    case MenuBack:
        return Back;
    default:
        return Choice;
    }
}

void SoundMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    switch (index) {
    case Square:
        SoundManager::instance().setSquare(!SoundManager::instance().square());
        emit dataChanged(QModelIndex(), QModelIndex());
        break;
    case SilentOnGround:
        SoundManager::instance().setSilentOnGround(!SoundManager::instance().silentOnGround());
        emit dataChanged(QModelIndex(), QModelIndex());
        break;
    case VolumeAugumentation:
    {
        NumericInput *ni = new NumericInput;

        ni->setValue(SoundManager::instance().tasCompensation());
        ni->setStep(0.05);
        ni->setMax(100);
        ni->setMin(0);
        ni->setPrecision(2);
        ni->setCaption(tr("Augumentation param."));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        SoundManager::instance().setTasCompensation(ni->value());
        delete ni;
        emit dataChanged(QModelIndex(),QModelIndex());
        break;
    }
    case Volume:
    {
        NumericInput *ni = new NumericInput;

        ni->setValue(SoundManager::instance().volumePercentage());
        ni->setStep(1);
        ni->setMax(100);
        ni->setMin(0);
        ni->setPrecision(0);
        ni->setCaption(tr("Volume"));
        ni->move(240/2 - ni->width()/2,320/2 - ni->height()/2);
        ni->exec();
        SoundManager::instance().setVolumePercentage(ni->value());
        delete ni;
        emit dataChanged(QModelIndex(),QModelIndex());
        break;
    }
    default:
        break;
    }
}

MenuListModel *SoundMenu::modelForIndex(int index)
{
    switch (index) {
    case Mixer:
        return new MixerSelectMenu(this);
    default:
        return nullptr;
    }
}

const QString SoundMenu::descAtIndex(int index) const
{
    switch (index) {
    case Mixer:
        return QString(tr("Get or set new sound mixer file. Account needs to be connected. New mixer files can be created via the web interface"));
    case Volume:
        return QString(tr("Set device base volume. Actual volume can be affected by tas overcompensation"));
    case VolumeAugumentation:
        return QString(tr("Used to increase sound as the TAS increases. This value will be added to the base volume for every unit over 40 km/h"));
    case SilentOnGround:
        return QString(tr("Used to disable variometer sounds while not in flight. Other warning sounds are still active even if silent on ground is set"));
    case Square:
        return QString(tr("Enables or disables square sound waveform. A square waveform is louder but less pleasant to the ear"));
    default:
        return QString();
    }
}
