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
#include "Avionics/AircraftManager.h"
#include "Utils/PowerOffManager.h"

mainui::mainui(QWidget *parent) :
    QWidget(parent),
    menuDialog(this, MenuDialog::Presentation::Embedded),
    ui(new Ui::mainui),
    mDynamicUi(this)
{
    ui->setupUi(this);

    connect(&HardwareManager::instance(),&HardwareManager::gpioPressed,this,&mainui::gpioPressed);
    connect(&HardwareManager::instance(),&HardwareManager::gpioLongPressed,this,&mainui::gpioLongPressed);

    connect(&HardwareManager::instance(),&HardwareManager::gpioDown,this,&mainui::gpioDown);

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

    connect(&TermalingDetectorManager::instance(),&TermalingDetectorManager::termalingStart,&mDynamicUi,&DynamicUi::activateTermal);
    connect(&TermalingDetectorManager::instance(),&TermalingDetectorManager::termalingStop,&mDynamicUi,&DynamicUi::deactivateTermal);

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
    delete ui;
    qDebug()<<"Closing mainUi";
}

void mainui::gpioPressed(int btn)
{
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
            mDynamicUi.keyF();
        }
    }
}

void mainui::gpioLongPressed(int btn)
{
    if(ApplicationManager::instance().isActiveWidget(this))
    {
        if(btn == 1)
        {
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
