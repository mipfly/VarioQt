#include "mainui.h"
#include <QApplication>

#include "Nmea/NmeaParserManager.h"
#include "Hardware/SysGpio.h"
#include "Threads/Fb2SPIThread.h"
#include "DataSources/LocalServer.h"
#include "Avionics/AircraftManager.h"

#include "Sound/SoundManager.h"

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

#ifdef __ARMEL__
    SysGpio btn1(136,1);
    btn1.setDirection(SysGpio::PinDirection::Input);
    btn1.setLongPressTimeout(500);

    Fb2SPIThread fbThread;
    fbThread.start();
#endif

    SoundManager *sm;
    sm->instance().setVolumePercentage(10);

    LocalServerConnection ls("/tmp/MipFlyLoggerServerGPS");

    NmeaParserManager *parserManager;

    QObject::connect(&ls,
                     &LocalServerConnection::dataReady,
                     &parserManager->instance().parser,
                     &NmeaParser::parseMessage);

    AircraftManager *am;

    QObject::connect(&parserManager->instance().parser,
                     &NmeaParser::fixSpeedReceived,
                     &am->instance().aircraft,
                     &Aircraft::speedChanged);

    /*
    QObject::connect(&ls,SIGNAL(dataReady(QString)),
                     &parserManager->instance().parser,
                     SLOT(parseMessage(QString)));*/

    mainui w;
    w.show();

    a.exec();
    return 0;
}
