#include "mainui.h"
#include <QApplication>

#include "Nmea/NmeaParserManager.h"
#include "Hardware/SysGpio.h"
#include "Threads/Fb2SPIThread.h"
#include "DataSources/LocalServer.h"
#include "Avionics/AircraftManager.h"
#include "Avionics/VarioAverageManager.h"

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

    LocalServerConnection ls("/tmp/MipFlyLoggerServerGPS");

    QObject::connect(&ls,
                     &LocalServerConnection::dataReady,
                     &NmeaParserManager::instance().parser,
                     &NmeaParser::parseMessage);

    QObject::connect(&NmeaParserManager::instance().parser,
                     &NmeaParser::fixSpeedReceived,
                     &AircraftManager::instance().aircraft,
                     &Aircraft::setSpeed);

    QObject::connect(&NmeaParserManager::instance().parser,
                     &NmeaParser::varioVerticalSpeedChanged,
                     &AircraftManager::instance().aircraft,
                     &Aircraft::setVerticalSpeed);


    QObject::connect(&NmeaParserManager::instance().parser,
                     &NmeaParser::varioVerticalSpeedChanged,
                     &VarioAverageManager::instance(),
                     &VarioAverageManager::pushValue
                     );

    QObject::connect(&AircraftManager::instance().aircraft,
                     &Aircraft::cmpsChanged,
                     &SoundManager::instance(),
                     &SoundManager::setCmps
                     );

    /*
    QObject::connect(&ls,SIGNAL(dataReady(QString)),
                     &parserManager->instance().parser,
                     SLOT(parseMessage(QString)));*/

    mainui w;
    w.show();

    a.exec();
    return 0;
}
