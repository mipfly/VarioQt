#include "ApplicationManager.h"
#include "Application/PlatformServices.h"

#include <QFontDatabase>
#include <QApplication>
#include <QDebug>
#include "Application/VarioQSettings.h"
#include "Application/TimezoneManager.h"
#include <QThread>
#include <QWidget>
#include "MenuDialog.h"
#include "mainui.h"

ApplicationManager::ApplicationManager(QObject *parent) : QObject(parent)
{
    VarioQSettings settings;
    QString language = settings.value("ApplicationManager/language","English").toString();
    mLandscapeMode = settings.value("ApplicationManager/landscapeMode",false).toBool();
    translator.load("languages/"+language);

    PlatformServices::setDisplayOrientation(mLandscapeMode);
}

bool ApplicationManager::landscapeMode() const
{
    return mLandscapeMode;
}

void ApplicationManager::setLandscapeMode(bool newLandscapeMode)
{
    mLandscapeMode = newLandscapeMode;
    VarioQSettings settings;
    settings.setValue("ApplicationManager/landscapeMode",newLandscapeMode);
    PlatformServices::setDisplayOrientation(mLandscapeMode);
    for(int i=0;i<mOrderedWindgetList.count();i++)
    {
        QWidget* widget = mOrderedWindgetList[i];
        MenuDialog* menuDialog = dynamic_cast<MenuDialog*>(widget);
        if (menuDialog) {
            // Successfully cast to MenuDialog
            menuDialog->updateOrientation();
        } else {
            qDebug() << "Widget at index" << i << "is not a MenuDialog";
        }

        // Attempt to cast to mainui
        mainui* mainUi = dynamic_cast<mainui*>(widget);
        if (mainUi) {
            // Successfully cast to mainui, call the updateOrientation method
            mainUi->updateOrientation();
        } else {
            qDebug() << "Widget at index" << i << "is not a mainui";
        }
    }
}

void ApplicationManager::showGpsStatusPage()
{
    for(int i = 0; i < mOrderedWindgetList.count(); i++)
    {
        mainui *mainUi = dynamic_cast<mainui*>(mOrderedWindgetList[i]);
        if (mainUi)
        {
            mainUi->showGpsStatusPage();
            return;
        }
    }
}

bool ApplicationManager::getTtyMode() const
{
    return mTtyMode;
}

void ApplicationManager::setTtyMode(bool ttyMode)
{
    mTtyMode = ttyMode;
}

int ApplicationManager::getUpButton()
{
    return 2+(int)mLandscapeMode;
}

int ApplicationManager::getDownButton()
{
    return 3-(int)mLandscapeMode;
}

void ApplicationManager::init()
{
    QApplication::setOrganizationName("Techswarm");
    QApplication::setOrganizationDomain("techswarm.ro");
#ifdef VARIOQT_DESKTOP
    QApplication::setApplicationName("VarioQtDesktop");
#else
    QApplication::setApplicationName("VarioQt2");
#endif

#ifdef __ARMEL__
    /*
    system("rm /mnt/mipfly/xinitrc");
    system("rm /mnt/mipfly/VarioQt.r");
    system("systemctl enable getty@ttyGS0.service");

    //workarround for bt not active
    system("modprobe btusb");
    QThread::sleep(2);
    system("systemctl start bluetooth");

    system("systemctl start obexpush.service");

    system("hwclock --hctosys --localtime");
    */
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
    /* The menu faces: the same Arial bitmaps PixelStr draws the instrument boxes
       with, converted to one font per size so Qt can use them. Each size is its
       own family — Qt binds a bitmap font to a single strike, so one file cannot
       serve several sizes. */
    for(int size : menuFontSizes())
    {
        const QString face = QString("resources/fonts/MipFlyArial%1.otb").arg(size);

        if(QFontDatabase::addApplicationFont(face) == -1)
            qDebug()<<"Error loading font"<<face;
    }
    TimezoneManager().setTiemzone();
}

/* The ST7306 panel is 1 bpp — Fb2SPIThread thresholds every pixel at 0x80, so
   there are no greys to absorb rounding. A font whose stems do not land on whole
   pixels comes out with some letters light and some heavy: rendered mono at
   22 px, Liberation Sans Narrow put 17% of its stems at 1 px and 65% at 2 px,
   which read as ragged. Scalable pixel faces avoid that only at whole multiples
   of the grid they were drawn on, which makes for a very coarse size ladder.

   So the menu uses the Arial bitmaps the instrument boxes already use, the ones
   in fonts/Arial*h.c that PixelStr draws. They are hand-sized at 14/15/16/18/19/
   22/24/29/32/34/37 px, so every size is exact by construction and the menu
   matches the rest of the UI. The .otb files are those same bitmaps converted
   glyph for glyph — text drawn through QFont is pixel-identical to PixelStr.

   Each size is a separate family ("MipFly Arial 16"), because Qt binds a bitmap
   font to one strike and ignores setPixelSize beyond it.

   Only the sizes actually shipped are listed here; the generator can emit the
   rest of the ladder (22/24/29/32/34/37) if a larger size is ever wanted. There
   is no bold face: these bitmaps already read heavy on the panel.

   The menu must still be drawn with QFont::NoAntialias (see
   MenuDialog::applyMenuFont) — on a 1 bpp panel antialiasing only turns clean
   edges into noise. */
QList<int> ApplicationManager::menuFontSizes()
{
    return QList<int>() << 14 << 15 << 16 << 18 << 19;
}

QString ApplicationManager::menuFontName()
{
    return QString("MipFly Arial %1").arg(menuFontSize());
}

int ApplicationManager::menuFontSize()
{
    VarioQSettings settings;
    const int size = settings.value("ApplicationManager/menuFontSize", 16).toInt();

    // A settings file written by hand (or by an older build) must not be able to
    // put the menu on a size that renders badly.
    if(!menuFontSizes().contains(size))
        return 16;

    return size;
}

void ApplicationManager::setMenuFontSize(int size)
{
    if(!menuFontSizes().contains(size))
        return;

    VarioQSettings settings;
    settings.setValue("ApplicationManager/menuFontSize", size);
}

void ApplicationManager::setLanguage(QString language)
{
    VarioQSettings settings;
    settings.setValue("ApplicationManager/language",language);
    translator.load("languages/"+language);
}

void ApplicationManager::pushNewWidget(QWidget *wdg)
{
    QWidget *previous = mOrderedWindgetList.isEmpty() ? nullptr : mOrderedWindgetList.last();
    mOrderedWindgetList.append(wdg);
    if (previous != wdg) emit activeWidgetChanged();
}

void ApplicationManager::deleteWidget(QWidget *wdg)
{
    QWidget *previous = mOrderedWindgetList.isEmpty() ? nullptr : mOrderedWindgetList.last();
    for(int i=0;i<mOrderedWindgetList.count();i++)
    {
        if(mOrderedWindgetList.at(i) == wdg)
        {
            mOrderedWindgetList.removeAt(i);
            break;
        }
    }
    QWidget *current = mOrderedWindgetList.isEmpty() ? nullptr : mOrderedWindgetList.last();
    if (previous != current) emit activeWidgetChanged();
}

QWidget *ApplicationManager::getLastWidget()
{
    return mOrderedWindgetList.last();
}

bool ApplicationManager::isActiveWidget(QWidget *wdg)
{
    return !mOrderedWindgetList.isEmpty() && wdg == mOrderedWindgetList.last();
}
