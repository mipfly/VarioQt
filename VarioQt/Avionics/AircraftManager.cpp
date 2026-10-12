#include "Avionics/FlightDataSession.h"
#include "AircraftManager.h"
#include "Ui/Warning.h"

#include "Application/VarioQSettings.h"

AircraftManager::AircraftManager(QObject *parent) : QObject(parent),
    flightTrail(1200)
{
    mTakeoffExists = false;
    connect(&aircraft, &Aircraft::coordChanged, this, [this](Coord coord) {
        if (!FlightDataSession::instance().isReplay() && coord.isValid())
            mLivePersistenceCoord = coord;
    });
    connect(&aircraft,&Aircraft::coordChanged,&lastLift,&LastLift::pushCoord);
    connect(&aircraft,&Aircraft::verticalSpeedChanged,&lastLift,&LastLift::pushVerticalSpeed);

    connect(&takeoffDetect,&TakeoffDetect::takeoff,this,&AircraftManager::doTakeoff);
    connect(&takeoffDetect,&TakeoffDetect::landed,this,&AircraftManager::doLand);

    VarioQSettings settings;

    if (settings.contains("AircraftManager/LastLat") && settings.contains("AircraftManager/LastLon")) {
        Coord c;
        c.setLat(settings.value("AircraftManager/LastLat").toDouble());
        c.setLon(settings.value("AircraftManager/LastLon").toDouble());
        aircraft.setCoord(c);
        // Saved position is a persistence/display fallback, never a fresh fix.
        aircraft.invalidateSourceField(int(FlightDataRouter::Field::Coordinate));
    }
}

AircraftManager::~AircraftManager()
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    VarioQSettings settings;
    if (!mLivePersistenceCoord.isValid()) return;
    settings.setValue("AircraftManager/LastLat",mLivePersistenceCoord.getLat().toDouble());
    settings.setValue("AircraftManager/LastLon",mLivePersistenceCoord.getLon().toDouble());
}

bool AircraftManager::takeoffExists() const
{
    return mTakeoffExists;
}

bool AircraftManager::flying() const
{
    return mFlying;
}

void AircraftManager::doTakeoff()
{
    aircraft.doTakeoff();
    mFlying = true;
    mTakeoffExists = true;
    Warning::showWarningSound(tr("INFO"),tr("Takeoff!"),5,"airland.wav");
}

void AircraftManager::doLand()
{
    aircraft.doLand();
    mFlying = false;
    Warning::showWarningSound(tr("INFO"),tr("Landed!"),5,"applause3.wav");
}

void AircraftManager::resetSourceState()
{
    aircraft.resetSourceState();
    mFlying = false; mTakeoffExists = false;
    takeoffDetect.resetSourceState();
    flightTrail.resetSourceState();
    lastLift.resetSourceState();
}
