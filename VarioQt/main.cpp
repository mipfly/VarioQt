#include "mainui.h"
#include <QApplication>

#include "Threads/Fb2SPIThread.h"
#include "DataSources/LocalServer.h"
#include "Application/ApplicationManager.h"
#include "Sound/SoundManager.h"

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    ApplicationManager::init();

#ifdef __ARMEL__
    Fb2SPIThread fbThread;
    fbThread.start();
#endif
    SoundManager::instance().playFile("bell.wav");
    mainui w;
    a.installEventFilter(&w);
    w.show();
    w.activateWindow();
    a.exec();
    return 0;
}
