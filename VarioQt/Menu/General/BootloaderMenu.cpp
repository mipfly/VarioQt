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

void requestFlashStandard()
{
    FirmwareUpdateController &controller = firmwareUpdate();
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
#endif

BootloaderMenu::BootloaderMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent)
{
}

int BootloaderMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return 6;
}

const QString BootloaderMenu::captionForIndex(int index) const
{
    if (index == FlashStandard) {
        return QString(tr("Flash Std."));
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

MenuListModel::MenuType BootloaderMenu::typeForIndex(int index) const
{
    if (index == FlashStandard) {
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
