#include "BootloaderMenu.h"

#include "Hardware/HardwareManager.h"
#include "Nmea/NmeaParserManager.h"

BootloaderMenu::BootloaderMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{
    watcher = new QFutureWatcher<bool>();
    connect(watcher,SIGNAL(finished()),this,SLOT(futureFinished()));
}

int BootloaderMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 7;
}

const QString BootloaderMenu::captionForIndex(int index) const
{
    if (index == FlashStandard) {
        return QString(tr("Flash Std."));
    }
    if (index == FlashExperimental) {
        return QString(tr("Flash Exp."));
    }
    if (index == CalibrateZ) {
        return QString(tr("Calibrate Z"));
    }
    if (index == CalibrateY) {
        return QString(tr("Calibrate Y"));
    }
    if (index == CalibrateX) {
        return QString(tr("Calibrate X"));
    }
    if (index == CalibrateMag) {
        return QString(tr("Calibrate Mag."));
    }
    return QString(tr("Back"));
}

void BootloaderMenu::handleCompensation(const  Eigen::Vector3f &hardIronOffset, const Eigen::Matrix3f &softIronMatrix)
{
    Warning::showWarning("INFO","Mag.Cal. Finished!");
    HardwareManager::instance().sendMagCal(hardIronOffset,softIronMatrix);
}

void BootloaderMenu::futureFinished()
{
    if(bl!=nullptr)
    {
        w->hide();
        w->deleteLater();
        bl->close();
        bl->deleteLater();
        HardwareManager::instance().enableReceive();
    }
    if(future.result() == true)Warning::showWarningSound("Bootloading","Done!");
    else Warning::showWarningSound("Bootloading","Fail!");
}

void BootloaderMenu::updateProgress(int percentage)
{
    w->setMessage(QString::number(percentage)+"%");
}

MenuListModel::MenuType BootloaderMenu::typeForIndex(int index) const
{
    if (index == FlashStandard) {
        return Choice;
    }
    if (index == FlashExperimental) {
        return Choice;
    }
    if (index == CalibrateZ) {
        return Choice;
    }
    if (index == CalibrateY) {
        return Choice;
    }
    if (index == CalibrateX) {
        return Choice;
    }
    if (index == CalibrateMag) {
        return Choice;
    }
    if(future.isRunning())return Choice;

    return Back;
}

void BootloaderMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void BootloaderMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    if(future.isRunning())return;
    if(index == FlashStandard)
    {
        w = new Warning();
        w->setTimeout(0);
        w->setIgnoreGpio(true);
        w->setCaption("Bootloading");
        w->setMessage("Busy");
        w->show();
        HardwareManager::instance().disableReceive();
        bl = new Bootloader(HardwareManager::instance().RESETPINNUMBER,"VarioSTM.bin","/dev/ttyS5");
        connect(bl,SIGNAL(progress(int)),this,SLOT(updateProgress(int)));
        bl->init();
        future=QtConcurrent::run(bl,&Bootloader::flash);
        watcher->setFuture(future);
    }
    if(index == FlashExperimental)
    {
        w = new Warning();
        w->setTimeout(0);
        w->setIgnoreGpio(true);
        w->setCaption("Bootloading");
        w->setMessage("Busy");
        w->show();
        HardwareManager::instance().disableReceive();
        bl = new Bootloader(HardwareManager::instance().RESETPINNUMBER,"VarioSTMExp.bin","/dev/ttyS5");
        connect(bl,SIGNAL(progress(int)),this,SLOT(updateProgress(int)));
        bl->init();
        future=QtConcurrent::run(bl,&Bootloader::flash);
        watcher->setFuture(future);
    }
    if(index == CalibrateZ)
    {
        Warning::showWarning("INFO","Calibrate Z");
        HardwareManager::instance().requestZCal();
    }
    if(index == CalibrateY)
    {
        Warning::showWarning("INFO","Calibrate Y");
        HardwareManager::instance().requestYCal();
    }
    if(index == CalibrateX)
    {
        Warning::showWarning("INFO","Calibrate X");
        HardwareManager::instance().requestXCal();
    }
    if(index == CalibrateMag)
    {
        Warning::showWarning("INFO","Calibrate mag");
        HardwareManager::instance().requestMagCal();
        connect(&NmeaParserManager::instance().parser,
                &NmeaParser::rawDataReceived,
                &magComp,
                &MagnetometerCompensation::onNewSensorData
                );
        connect(&magComp,
                &MagnetometerCompensation::compensationCalculated,
                this,
                &BootloaderMenu::handleCompensation);
        magComp.test();
    }
}

MenuListModel *BootloaderMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString BootloaderMenu::descAtIndex(int index) const
{
    switch(index) {
    case FlashStandard:
        return QString(tr("Load the standard firmware based only on pressure data"));
    case FlashExperimental:
        return QString(tr("Load the instant vario firmware based on pressure + accelerometer"));
    case CalibrateZ:
        return QString(tr("Lay the device flat on the back and calibrate"));
    case CalibrateY:
        return QString(tr("Lay the device flat on the left side and calibrate"));
    case CalibrateX:
        return QString(tr("Lay the device flat on the bottom (string side) and calibrate"));
    case CalibrateMag:
        return QString(tr("Start magnetometer calibration and rotate your device arround all axis for 1 minute to gather data"));
    default:
        return QString();
    }
}
