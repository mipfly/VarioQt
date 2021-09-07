#include "ApplicationManager.h"

#include <QFontDatabase>
#include <QApplication>
#include <QDebug>
#include "Application/VarioQSettings.h"
#include "Application/TimezoneManager.h"
#include <QThread>

ApplicationManager::ApplicationManager(QObject *parent) : QObject(parent)
{
    VarioQSettings settings;
    QString language = settings.value("ApplicationManager/language","English").toString();
    translator.load("languages/"+language);
}

bool ApplicationManager::getTtyMode() const
{
    return mTtyMode;
}

void ApplicationManager::setTtyMode(bool ttyMode)
{
    mTtyMode = ttyMode;
}

void ApplicationManager::init()
{
#ifdef __ARMEL__
    system("rm -r /var/log/*");
#endif
    QApplication::setOrganizationName("Techswarm");
    QApplication::setOrganizationDomain("techswarm.ro");
    QApplication::setApplicationName("VarioQt2");
#ifdef __ARMEL__
    system("rm /mnt/mipfly/xinitrc");
    system("rm /mnt/mipfly/VarioQt.r");
    system("systemctl enable getty@ttyGS0.service");

    //workarround for bt not active
    system("modprobe btusb");
    QThread::sleep(2);
    system("systemctl start bluetooth");

    system("systemctl start obexpush.service");

    system("hwclock --hctosys --localtime");
#endif
    qDebug()<<"Loading fonts";
    if(QFontDatabase::addApplicationFont("resources/fonts/PixelOperator.ttf") == -1)
    {
        qDebug()<<"Error loading font PixelOperator.ttf!";
    }
    if(QFontDatabase::addApplicationFont("resources/fonts/PixelOperator8.ttf") == -1)
    {
        qDebug()<<"Error loading font PixelOperator8.ttf!";
    }
    TimezoneManager().setTiemzone();
}

QString ApplicationManager::menuFontName()
{
    return QString("Pixel Operator");
}

int ApplicationManager::menuFontSize()
{
    return 12;
}

void ApplicationManager::setLanguage(QString language)
{
    VarioQSettings settings;
    settings.setValue("ApplicationManager/language",language);
    translator.load("languages/"+language);
}

void ApplicationManager::pushNewWidget(QWidget *wdg)
{
    mOrderedWindgetList.append(wdg);
}

void ApplicationManager::deleteWidget(QWidget *wdg)
{
    for(int i=0;i<mOrderedWindgetList.count();i++)
    {
        if(mOrderedWindgetList.at(i) == wdg)
        {
            mOrderedWindgetList.removeAt(i);
            break;
        }
    }
}

QWidget *ApplicationManager::getLastWidget()
{
    return mOrderedWindgetList.last();
}

bool ApplicationManager::isActiveWidget(QWidget *wdg)
{
    if(wdg == mOrderedWindgetList.last())return true;
    return false;
}
