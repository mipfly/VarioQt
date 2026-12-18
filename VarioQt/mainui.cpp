#include "Hardware/MagnetometerManager.h"
#include "Hardware/ButtonInputTrace.h"
#include "Ui/ChangeLog.h"
#include <QTimer>
#include <QTimer>
#include <QFile>
#include "mainui.h"
#include "ui_mainui.h"

#include <QDebug>
#include <QKeyEvent>

#include "Ui/Warning.h"
#include "Ui/ChooseInput.h"
#include "Avionics/TermalingDetectorManager.h"
#include "Hardware/HardwareManager.h"
#include "Application/ApplicationManager.h"
#include "Application/UpdateManager.h"
#include "Application/OsUpdateManager.h"
#include "Avionics/AircraftManager.h"
#include "Utils/PowerOffManager.h"
#include "Application/VarioQSettings.h"
#include "Application/SimulationPolicy.h"
#include <QResizeEvent>
#include <QFont>
#include <QFontMetrics>

mainui::mainui(QWidget *parent) :
    QWidget(parent),
    menuDialog(this, MenuDialog::Presentation::Embedded),
    mEndFlightDialog(this, MenuDialog::Presentation::Embedded),
    mEndFlightMenu(nullptr, this),
    mSettingsHold([this]() {
        return ApplicationManager::instance().isActiveWidget(this)
            && FlightDataSession::instance().state() == FlightDataSession::State::Live
            && AircraftManager::instance().flying()
            && (!mDemo || !mDemo->active())
            && !mEndFlightDialog.isVisible();
    }, this),
    ui(new Ui::mainui),
    mDynamicUi(this)
{
    ui->setupUi(this);
    QFont stFont = font();
    stFont.setStyleStrategy(QFont::StyleStrategy(stFont.styleStrategy() | QFont::NoSubpixelAntialias));
    setFont(stFont);

    connect(&HardwareManager::instance(),&HardwareManager::gpioPressed,this,&mainui::gpioPressed);
    connect(&HardwareManager::instance(),&HardwareManager::gpioLongPressed,this,&mainui::gpioLongPressed);

    connect(&HardwareManager::instance(),&HardwareManager::gpioDown,this,&mainui::gpioDown);

    connect(&HardwareManager::instance(),&HardwareManager::gpioReleased,this,&mainui::gpioReleased);
    DemoUiHost::Hooks demo;
    demo.canEnter = [] {
        auto &session = FlightDataSession::instance();
        return session.state() == FlightDataSession::State::Live && !session.recordingRequested()
            && !AircraftManager::instance().flying() && FlightDataRouter::instance().liveSideEffectsAllowed()
            && !FlightDataRouter::instance().transitionPending()
            && PowerOffManager::instance().intent() == PowerOffManager::Intent::None;
    };
    demo.shutdownRequested = [] { return PowerOffManager::instance().intent() != PowerOffManager::Intent::None; };
    demo.navigate = [this](int button) {
        if (button == 2) mDynamicUi.keyPrew(); else mDynamicUi.keyNext();
        placeDemoIndicator();
    };
    demo.returned = [this](const QString &error) {
        menuDialog.setProperty("demoRetiredButtons",mDemo->heldButtons() & ((1u<<2)|(1u<<3)));
        if (PowerOffManager::instance().intent() != PowerOffManager::Intent::None) return;
        menuDialog.show(); // preserve current menu model/index; no reset-to-root
        Q_UNUSED(error) // the platform host reports a failed return after this hook
    };
    mDemo = SimulationPolicy::createDemoUi(this,std::move(demo));
    connect(&menuDialog,&MenuDialog::demoRequested,this,&mainui::startDemo);
    mDynamicUi.showPage(1);

    // Release notes, once, on the first start after an update — after the
    // page is up and the start-up warnings have had their say.
    QTimer::singleShot(6000, []() { ChangeLog::showIfUpdated(); });
    ApplicationManager::instance().pushNewWidget(this);
#ifdef __ARMEL__
    connect(&UpdateManager::instance(),&UpdateManager::newVersionAvailable,this,&mainui::updateAvailableProcess);
#endif
    connect(&UpdateManager::instance(),&UpdateManager::newMessage,this,&mainui::displayMessage);
    connect(&UpdateManager::instance(),&UpdateManager::success,this,&mainui::updateSuccessfullProcess);
    MagnetometerManager::instance(); // compass: forward vector, calibration copy, declination
    connect(&OsUpdateManager::instance(),&OsUpdateManager::newMessage,this,&mainui::displayMessage);
    connect(&OsUpdateManager::instance(),&OsUpdateManager::stepAvailable,this,&mainui::osUpdateAvailableProcess);
    connect(&OsUpdateManager::instance(),&OsUpdateManager::installed,this,&mainui::updateSuccessfullProcess);

    mEndFlightDialog.setRootMenu(&mEndFlightMenu);
    mEndFlightDialog.setCloseOnRootBack(true);
    connect(&mSettingsHold, &SettingsHoldController::holdConfirmed, this, [this]() {
        if (!ApplicationManager::instance().isActiveWidget(this)) return;
        if (FlightDataSession::instance().state() != FlightDataSession::State::Live) return;
        if (!AircraftManager::instance().flying()) return;
        mEndFlightDialog.move(this->frameGeometry().x() + (this->width() - mEndFlightDialog.width()) / 2,
                              this->frameGeometry().y() + (this->height() - mEndFlightDialog.height()) / 2);
        mEndFlightDialog.show();
    });
    connect(&mEndFlightMenu, &EndFlightMenu::confirmed, this, []() {
        const bool terminated = AircraftManager::instance().takeoffDetect.manualLand();
        // A failed STOPREC is reported by HardwareManager for automatic and manual landings alike.
        Q_UNUSED(terminated);
    });
    connect(&AircraftManager::instance().takeoffDetect, &TakeoffDetect::landed, this, [this]() {
        mSettingsHold.cancel();
        if (mEndFlightDialog.isVisible()) {
            mEndFlightDialog.hide();
        }
    });
    connect(&FlightDataRouter::instance(), &FlightDataRouter::sourceResetRequired, this, [this]() {
        mSettingsHold.cancel();
        if (mEndFlightDialog.isVisible()) {
            mEndFlightDialog.hide();
        }
    });
    connect(&ApplicationManager::instance(), &ApplicationManager::activeWidgetChanged, this, [this]() {
        if (!ApplicationManager::instance().isActiveWidget(this)) {
            mSettingsHold.cancel();
        }
    });

    mDynamicUi.bindThermalDetector(TermalingDetectorManager::instance());
    // Reconcile after menu/dialog registration has settled, without polling.
    connect(&ApplicationManager::instance(), &ApplicationManager::activeWidgetChanged,
            &mDynamicUi, &DynamicUi::reconcileThermalPage, Qt::QueuedConnection);

    connect(&mDynamicUi,SIGNAL(showNavMenu(BasicUiElement*)),this,SLOT(showNavMenu(BasicUiElement*)));
    connect(&mDynamicUi,SIGNAL(showFAIMenu(BasicUiElement*)),this,SLOT(showFAIMenu(BasicUiElement*)));
    connect(&mDynamicUi,SIGNAL(showAirspaceMenu()),this,SLOT(showAirspaceMenu()));

    connect(&ApplicationManager::instance().obexProcessor,&ObexProcessor::fileReceivedMsg,this,&mainui::displayInfo);
}

void mainui::updateOrientation()
{

}

void mainui::showGpsStatusPage()
{
    mDynamicUi.activateGpsStatus();
}

mainui::~mainui()
{
    delete mDemo; mDemo = nullptr; // stop/fence before child widgets and menu retire
    delete ui;
    qDebug()<<"Closing mainUi";
}

void mainui::gpioPressed(int btn)
{
#ifdef VARIOQT_INPUT_TRACE
    auto inputContext=mDemo?mDemo->inputTraceContext():ButtonInputTrace::Context();
    inputContext.active=ApplicationManager::instance().isActiveWidget(this);
    ButtonInputTrace::event("ui.admit","bus","Short",btn,0,inputContext);
#endif
    if (ApplicationManager::instance().isActiveWidget(this) && mDemo
            && mDemo->button(btn,DemoUiHost::Event::Short)) return;
    if(ApplicationManager::instance().isActiveWidget(this))
    {
        if(btn==2)
        {
            mDynamicUi.keyPrew();
        }
        if(btn==3)
        {
            mDynamicUi.keyNext();
        }
        if(btn==4)
        {
            mDynamicUi.keyEnter();
        }
        if(btn == 1)
        {
            if (mSettingsHold.onSettingsShortPress()) return;
            mDynamicUi.keyF();
        }
    }
}

void mainui::gpioLongPressed(int btn)
{
#ifdef VARIOQT_INPUT_TRACE
    auto inputContext=mDemo?mDemo->inputTraceContext():ButtonInputTrace::Context();
    inputContext.active=ApplicationManager::instance().isActiveWidget(this);
    ButtonInputTrace::event("ui.admit","bus","Long",btn,0,inputContext);
#endif
    if (ApplicationManager::instance().isActiveWidget(this) && mDemo
            && mDemo->button(btn,DemoUiHost::Event::Long)) return;
    if(ApplicationManager::instance().isActiveWidget(this))
    {
        if(btn == 1)
        {
            if (mSettingsHold.onSettingsLongPress()) return;
            menuDialog.move(this->frameGeometry().x() + (this->width() - menuDialog.width()) / 2, this->frameGeometry().y() + (this->height() - menuDialog.height()) / 2);
            menuDialog.checkDescAtLastIndex();
            menuDialog.show();
        }
        if(btn == 4)
        {
            if(AircraftManager::instance().flying())return;
            ChooseInput *ci = new ChooseInput;
            ci->setCaption(tr("Power off"));
            ci->setValue(tr("Power Off"));
            ci->setChouse1(tr("Pwr. Off"));
            ci->setChouse2(tr("Restart"));
            ci->setChouse3(tr("Cancel"));

            ci->exec();

            if(ci->choice()==1)
            {
#ifndef __ARMEL__
                if (PowerOffManager::instance().exitProgram())
                    Warning::showWarning(tr("INFO"), tr("Exiting"), 5);
                else
                    Warning::showWarning(tr("Unavailable"), tr("Flying or exiting"), 5);
#else
                if (PowerOffManager::instance().powerOff())
                    Warning::showWarning(tr("INFO"), tr("Powering Off!"), 5);
                else
                    Warning::showWarning(tr("Unavailable"), tr("Flying or exiting"), 5);
#endif
            }
            if(ci->choice()==2)
            {
#ifndef __ARMEL__

#else
                if (PowerOffManager::instance().reboot())
                    Warning::showWarning(tr("INFO"), tr("Restarting!"), 5);
                else
                    Warning::showWarning(tr("Unavailable"), tr("Flying or exiting"), 5);
#endif
            }
        }
    }
    else
    {
        qDebug()<<"MainUi is not the active window";
    }
}

void mainui::gpioDown(int btn)
{
#ifdef VARIOQT_INPUT_TRACE
    auto inputContext=mDemo?mDemo->inputTraceContext():ButtonInputTrace::Context();
    inputContext.active=ApplicationManager::instance().isActiveWidget(this);
    ButtonInputTrace::event("ui.admit","bus","Down",btn,0,inputContext);
#endif
    if (ApplicationManager::instance().isActiveWidget(this) && mDemo)
        mDemo->button(btn,DemoUiHost::Event::Down);
    if (btn == 1) {
        mSettingsHold.onSettingsDown();
    }
}
void mainui::gpioReleased(int btn)
{
#ifdef VARIOQT_INPUT_TRACE
    auto inputContext=mDemo?mDemo->inputTraceContext():ButtonInputTrace::Context();
    inputContext.active=ApplicationManager::instance().isActiveWidget(this);
    ButtonInputTrace::event("ui.admit","bus","Released",btn,0,inputContext);
#endif
    if (mDemo) mDemo->button(btn,DemoUiHost::Event::Released);
    if (btn == 1) {
        mSettingsHold.onSettingsReleased();
    }
    if (btn >= 1 && btn <= 3)
        menuDialog.setProperty("demoRetiredButtons",menuDialog.property("demoRetiredButtons").toUInt() & ~(1u<<btn));
}
void mainui::startDemo()
{
    if (!ApplicationManager::instance().isActiveWidget(&menuDialog)) return;
    if (!mDemo) return; // no DEMO on this target; nothing is read or launched
    if (mDemo->launchFromSettings(ApplicationManager::instance().getUpButton())) menuDialog.hide();
}
void mainui::placeDemoIndicator()
{
    if (mDemo) mDemo->place();
}
void mainui::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event); placeDemoIndicator();
}

void mainui::displayMessage(QString caption, QString message)
{
    Warning::showWarning(caption,message);
}

void mainui::displayInfo(QString file)
{
    Warning::showWarningSound(tr("INFO"),file,5);
}

void mainui::updateAvailableProcess()
{
    if(AircraftManager::instance().flying())return;
    ChooseInput *ci = new ChooseInput;
    ci->setCaption(tr("New Update"));
    ci->setValue(tr("Update?"));
    ci->setChouse1(tr("Update"));
    ci->setChouse2(tr("Postpone"));
    ci->setChouse3(tr("Cancel"));

    ci->exec();
    if(ci->choice() == 3)UpdateManager::instance().setLatestInstalled();
    if(ci->choice() == 2)return;
    if(ci->choice() == 1)UpdateManager::instance().update();
}

void mainui::osUpdateAvailableProcess(const QString &from, const QString &to)
{
    if(AircraftManager::instance().flying())return;
    ChooseInput *ci = new ChooseInput;
    ci->setCaption(tr("System update"));
    ci->setValue(from + " > " + to);
    ci->setChouse1(tr("Update"));
    ci->setChouse3(tr("Later"));
    ci->exec();
    const int choice = ci->choice();
    delete ci;
    if(choice == 1)OsUpdateManager::instance().install();
}

void mainui::updateSuccessfullProcess()
{
#ifdef VARIOQT_DESKTOP
    displayMessage(tr("Update"), tr("Unavailable on desktop"));
#else
    if (PowerOffManager::instance().reboot())
        Warning::showWarning(tr("Success"),tr("Rebooting!"), 5);
    else
        Warning::showWarning(tr("Unavailable"), tr("Flying or exiting"), 5);
#endif
}

void mainui::showNavMenu(BasicUiElement* taskPlot)
{
    menuDialog.move(this->frameGeometry().x() + (this->width() - menuDialog.width()) / 2, this->frameGeometry().y() + (this->height() - menuDialog.height()) / 2);
    menuDialog.goToNav(taskPlot);
    menuDialog.checkDescAtLastIndex();
    menuDialog.show();
}

void mainui::showFAIMenu(BasicUiElement *trianglePlot)
{
    menuDialog.move(this->frameGeometry().x() + (this->width() - menuDialog.width()) / 2, this->frameGeometry().y() + (this->height() - menuDialog.height()) / 2);
    menuDialog.goToFAI(trianglePlot);
    menuDialog.checkDescAtLastIndex();
    menuDialog.show();
}

void mainui::showAirspaceMenu()
{
    menuDialog.move(this->frameGeometry().x() + (this->width() - menuDialog.width()) / 2, this->frameGeometry().y() + (this->height() - menuDialog.height()) / 2);
    menuDialog.goToAirspace();
    menuDialog.show();
}

bool mainui::eventFilter(QObject *o, QEvent *e)
{
    //qDebug()<<"eventFilter "<<e->type()<<o;
    Q_UNUSED ( o )
    if ( e->type() == QEvent::KeyPress ) {
        // special processing for key press
        QKeyEvent *k = (QKeyEvent *)e;
        HardwareManager::instance().gpioEmulator.keyPressed(k->key());
        return true; // eat event
    } else {
        // standard event processing
        return false;
    }
}

template<typename EnumType>
QString ToString(const EnumType& enumValue)
{
    const char* enumName = qt_getEnumName(enumValue);
    const QMetaObject* metaObject = qt_getEnumMetaObject(enumValue);
    if (metaObject)
    {
        const int enumIndex = metaObject->indexOfEnumerator(enumName);
        return QString("%1::%2::%3").arg(metaObject->className(), enumName, metaObject->enumerator(enumIndex).valueToKey(enumValue));
    }

    return QString("%1::%2").arg(enumName).arg(static_cast<int>(enumValue));
}
