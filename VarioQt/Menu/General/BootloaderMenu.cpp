#include "BootloaderMenu.h"

#include "Hardware/HardwareManager.h"
#include "Nmea/NmeaParserManager.h"
#include "Hardware/FirmwareUpdateController.h"

#ifndef VARIOQT_DESKTOP
#include "Avionics/AircraftManager.h"
#include "Avionics/FlightDataSession.h"
#include "Hardware/SysGpio.h"
#include "Ui/ChooseInput.h"
#include <QCoreApplication>
#include <QPointer>
#include <memory>

// MCU-2A/2B binding of the Flash Std. operation to the running instrument.
namespace {
QString fwTr(const char *text) { return QCoreApplication::translate("FirmwareUpdateController", text); }

class SysGpioResetLine : public McuResetLine
{
public:
    explicit SysGpioResetLine(int pin) : mPin(pin, -1) {}
    void prepare() override { mPin.writePin(1); mPin.setDirection(SysGpio::PinDirection::Output); }
    void set(int level) override { mPin.writePin(level); }
private:
    SysGpio mPin; // destroyed on the worker thread: the line is handed back as an input
};

FirmwareUpdateHost::CommandResult hostResult(LocalServerConnection::CommandResult result)
{
    switch (result) {
    case LocalServerConnection::CommandResult::Written: return FirmwareUpdateHost::CommandResult::Written;
    case LocalServerConnection::CommandResult::NotConnected: return FirmwareUpdateHost::CommandResult::NotConnected;
    case LocalServerConnection::CommandResult::Uncertain: break;
    }
    return FirmwareUpdateHost::CommandResult::Uncertain;
}

class LiveFirmwareUpdateHost : public FirmwareUpdateHost
{
public:
    CommandResult suspendSensorLink() override { return hostResult(HardwareManager::instance().disableReceive()); }
    CommandResult resumeSensorLink() override { return hostResult(HardwareManager::instance().enableReceive()); }
    QString blockReason() const override
    {
        const TakeoffDetect::Evidence flight = AircraftManager::instance().takeoffDetect.evidence();
        if (flight.flying || flight.flightActive || flight.landingPending) return fwTr("Flight active");
        if (FlightDataSession::instance().recordingRequested()) return fwTr("Recording active");
        return QString();
    }
    Bootloader::Platform platform() override
    {
        static SteadyMcuClock clock;
        const int pin = HardwareManager::instance().RESETPINNUMBER;
        Bootloader::Platform p;
        p.makeSerial = []() { return makeQtMcuSerialLink(QStringLiteral("/dev/ttyS0")); };
        p.makeReset = [pin]() { return std::unique_ptr<McuResetLine>(new SysGpioResetLine(pin)); };
        p.useReset = pin >= 0;
        p.clock = &clock;
        return p;
    }
};

FirmwareUpdateController &firmwareUpdate()
{
    static LiveFirmwareUpdateHost host;
    static FirmwareUpdateController *controller = nullptr;
    if (!controller) {
        controller = new FirmwareUpdateController(host, qApp); // outlives every menu instance
        QObject::connect(&NmeaParserManager::instance().parser, &NmeaParser::varioVerticalSpeedChanged,
                         controller, [](Speed) { if (controller) controller->noteSensorSample(); });
        QObject::connect(controller, &FirmwareUpdateController::finished, controller,
                         [](FirmwareUpdateController::Summary summary) {
            const QPair<QString, QString> text = FirmwareUpdateController::userMessage(summary);
            Warning::showWarningSound(text.first, text.second, 10);
        });
    }
    return *controller;
}

void startFlash(const QByteArray &firmware);

void requestFlashStandard()
{
    if (FirmwareUpdateController::anyActive()) return;
    static LiveFirmwareUpdateHost probe;
    const QString blocked = probe.blockReason();
    if (!blocked.isEmpty()) {
        Warning::showWarning(fwTr("Not started"), blocked, 5);
        return;
    }
    // Validate the file before the logger or the MCU is touched.
    QByteArray firmware;
    QString error;
    if (!FirmwareUpdateController::loadFirmware(QStringLiteral("MipFlyOne.binenc"), &firmware, &error)) {
        Warning::showWarning(fwTr("Not started"), error, 5);
        return;
    }
    ChooseInput confirm;
    confirm.setCaption(fwTr("Flash MCU"));
    confirm.setValue(fwTr("Confirm?"));
    confirm.setChouse1(fwTr("Cancel"));
    confirm.setChouse3(fwTr("Ok"));
    confirm.exec();
    if (confirm.choice() != 3 || FirmwareUpdateController::anyActive()) return;
    startFlash(firmware);
}

void startFlash(const QByteArray &firmware)
{
    FirmwareUpdateController &controller = firmwareUpdate();
    QPointer<Warning> busy = new Warning();
    busy->setTimeout(0);
    busy->setIgnoreGpio(true);
    busy->setCaption(fwTr("Bootloading"));
    busy->setMessage(fwTr("Busy"));
    busy->show();
    auto progress = QObject::connect(&controller, &FirmwareUpdateController::progress, busy.data(),
                                     [busy](int percent) { if (busy) busy->setMessage(QString::number(percent) + "%"); });
    auto stage = QObject::connect(&controller, &FirmwareUpdateController::stageChanged, busy.data(),
                                  [busy](QString text) { if (busy) busy->setMessage(text); });
    auto done = std::make_shared<QMetaObject::Connection>();
    *done = QObject::connect(&controller, &FirmwareUpdateController::finished, busy.data(),
                             [busy, progress, stage, done](FirmwareUpdateController::Summary) {
        QObject::disconnect(progress);
        QObject::disconnect(stage);
        QObject::disconnect(*done);
        if (busy) { busy->hide(); busy->deleteLater(); }
    });
    if (!controller.start(firmware) && busy) { busy->hide(); busy->deleteLater(); }
}
}

/* Bench hook ("flashmcu" in /tmp/varioqt.cmd): Flash Std. with the same
   checks, without the confirmation. */
QString BootloaderMenu::flashFromBench()
{
    if (FirmwareUpdateController::anyActive()) return QStringLiteral("busy");
    static LiveFirmwareUpdateHost probe;
    const QString blocked = probe.blockReason();
    if (!blocked.isEmpty()) return blocked;
    QByteArray firmware;
    QString error;
    if (!FirmwareUpdateController::loadFirmware(QStringLiteral("MipFlyOne.binenc"), &firmware, &error))
        return error;
    startFlash(firmware);
    return QString();
}
#else
QString BootloaderMenu::flashFromBench() { return QStringLiteral("desktop"); }
#endif
#include "Ui/ImuCalibration.h"
#include "Ui/MagCalibration.h"

BootloaderMenu::BootloaderMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{
}

int BootloaderMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return MenuBack + 1;
}

const QString BootloaderMenu::captionForIndex(int index) const
{
    if (index == FlashStandard) {
        return QString(tr("Flash Std."));
    }
    if (index == GyroCal) {
        return QString(tr("Gyro calibration"));
    }
    if (index == AccelCal) {
        return QString(tr("Accel. calibration"));
    }
    if (index == ShowCal) {
        return QString(tr("Show calibration"));
    }
    if (index == ResetGyroCal) {
        return QString(tr("Reset gyro cal."));
    }
    if (index == ResetAccelCal) {
        return QString(tr("Reset accel. cal."));
    }
    if (index == CalibrateMag) {
        return QString(tr("Compass calibration"));
    }
    if (index == SensorDump) {
        return QString(tr("Sensor dump 30s"));
    }
    return QString(tr("Back"));
}

MenuListModel::MenuType BootloaderMenu::typeForIndex(int index) const
{
    if (index == FlashStandard) {
        return Choice;
    }
    if (index == GyroCal || index == AccelCal || index == ShowCal
            || index == ResetGyroCal || index == ResetAccelCal) {
        return Choice;
    }
    if (index == CalibrateMag) {
        return Choice;
    }
    if (index == SensorDump) {
        return Choice;
    }
    if(FirmwareUpdateController::anyActive())return Choice; // menu cannot be left while flashing

    return Back;
}

void BootloaderMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void BootloaderMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
#ifdef VARIOQT_DESKTOP
    Q_UNUSED(index);
    Q_UNUSED(menuDialog);
    Warning::showWarning(tr("Firmware"), tr("Unavailable on desktop"), 2);
#else
    Q_UNUSED ( menuDialog )
    if(FirmwareUpdateController::anyActive())return; // every entry is inert while flashing
    if(index == FlashStandard)
    {
        requestFlashStandard();
    }
    // Run by the vario board itself; see Ui/ImuCalibration.h.
    if(index == GyroCal)       ImuCalibration::open(ImuCalibration::Gyro);
    if(index == AccelCal)      ImuCalibration::open(ImuCalibration::Accel);
    if(index == ShowCal)       ImuCalibration::open(ImuCalibration::Show);
    if(index == ResetGyroCal)  ImuCalibration::open(ImuCalibration::ResetGyro);
    if(index == ResetAccelCal) ImuCalibration::open(ImuCalibration::ResetAccel);
    if(index == SensorDump)
    {
        HardwareManager::instance().startSensorDump(30);
        Warning::showWarning("INFO","Sensor dump 30s");
    }
    if(index == CalibrateMag)  MagCalibration::start();
#endif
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
        return QString(tr("Load the standard firmware"));
    case GyroCal:
        return QString(tr("Lay the unit on a table and leave it untouched for 30 s"));
    case AccelCal:
        return QString(tr("Rest the unit still on each of its 6 sides, in any order"));
    case ShowCal:
        return QString(tr("Show the gyro and accelerometer calibration stored in the sensor board"));
    case ResetGyroCal:
        return QString(tr("Erase the gyro calibration"));
    case ResetAccelCal:
        return QString(tr("Erase the accelerometer calibration"));
    case CalibrateMag:
        return QString(tr("Calibrate the compass: hold the unit upright, then turn it slowly in every direction, away from metal"));
    case SensorDump:
        return QString(tr("Raw sensor data for 30 s, saved to sensors.log"));
    default:
        return QString();
    }
}
