#include "mainui.h"
#include "ui_mainui.h"

#include <QDebug>
#include <QKeyEvent>

#include "Ui/GndSpeedBox.h"
#include "Ui/Utils/UiElementDescriptor.h"

#include "Hardware/HardwareManager.h"
#include "Application/ApplicationManager.h"

mainui::mainui(QWidget *parent) :
    QWidget(parent),
    menuDialog(this),
    ui(new Ui::mainui),
    mDynamicUi(this)
{
    ui->setupUi(this);

    connect(&HardwareManager::instance(),&HardwareManager::gpioPressed,this,&mainui::gpioPressed);
    connect(&HardwareManager::instance(),&HardwareManager::gpioLongPressed,this,&mainui::gpioLongPressed);

    mDynamicUi.showPage(1);
    ApplicationManager::instance().pushNewWidget(this);
}

mainui::~mainui()
{
    delete ui;
}

void mainui::gpioPressed(int btn)
{
    if(ApplicationManager::instance().isActiveWidget(this))
    {
        if(btn==1)
        {
            mDynamicUi.keyPrew();
        }
        if(btn==2)
        {
            mDynamicUi.keyNext();
        }
        if(btn==3)
        {
            mDynamicUi.keyEnter();
        }
    }
}

void mainui::gpioLongPressed(int btn)
{
    if(ApplicationManager::instance().isActiveWidget(this))
    {
        if(btn == 3)
        {
            menuDialog.move(this->frameGeometry().x() + (this->width() - menuDialog.width()) / 2, this->frameGeometry().y() + (this->height() - menuDialog.height()) / 2);
            menuDialog.checkDescAtLastIndex();
            menuDialog.show();
        }
        if(btn == 2)
        {
            mDynamicUi.keyF();
        }
    }
    else
    {
        qDebug()<<"MainUi is not the active window";
    }
}

bool mainui::eventFilter(QObject *o, QEvent *e)
{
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
