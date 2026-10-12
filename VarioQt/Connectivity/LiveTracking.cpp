#include "Avionics/FlightDataSession.h"
#include "LiveTracking.h"
#include "Connectivity/AccountConnectionManager.h"
#include "Connectivity/NetUtils.h"
#include "Connectivity/NetStatsManager.h"
#include "Avionics/AircraftManager.h"
#include "Application/VarioQSettings.h"

LiveTracking::LiveTracking(QObject *parent) : QObject(parent)
{
    connect(&timer,&QTimer::timeout,this,&LiveTracking::updateTimerEvent);
    timer.start(1000);
    VarioQSettings settings;
    mLiveTrackingEnabled = settings.value("LiveTracking/Enabled",true).toBool();
    manager = new QNetworkAccessManager();
    connect(manager,SIGNAL(finished(QNetworkReply*)),this,SLOT(managerFinished(QNetworkReply*)));
}

LiveTracking::~LiveTracking()
{
    manager->deleteLater();
}

bool LiveTracking::liveTrackingEnabled() const
{
    return mLiveTrackingEnabled;
}

void LiveTracking::setLiveTrackingEnabled(bool liveTrackingEnabled)
{
    mLiveTrackingEnabled = liveTrackingEnabled;
    VarioQSettings settings;
    settings.setValue("LiveTracking/Enabled",mLiveTrackingEnabled);
    timer.start(1000);
}

void LiveTracking::updateTimerEvent()
{
#ifdef VARIOQT_DESKTOP
    return; // Desktop does not upload flight telemetry.
#else
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    if(!mLiveTrackingEnabled)
    {
        timer.stop();
        return;
    }
    if(managerFinishedState == false || AccountConnectionManager::accountId()=="")return;
    if(AircraftManager::instance().aircraft.coord().getLat().toDouble() == 0 ||
            AircraftManager::instance().aircraft.gpsHeight().toMeters() == 0)return;
    QString url = NetUtils::host + "store?ts=";
    url+=QString::number(QDateTime::currentMSecsSinceEpoch()/1000);

    url+="&lat="+QString::number(AircraftManager::instance().aircraft.coord().getLat().toDouble());
    url+="&long="+QString::number(AircraftManager::instance().aircraft.coord().getLon().toDouble());
    url+="&alt="+QString::number(AircraftManager::instance().aircraft.gpsHeight().toMeters());
    url+="&dir="+QString::number(0);
    url+="&speed="+QString::number(AircraftManager::instance().aircraft.speed().toKilometersPerHour());
    url+="&id="+AccountConnectionManager::accountId();
    url+="&apiKey="+AccountConnectionManager::accountKey();
    url+="&flightId="+QString::number(AircraftManager::instance().takeoffDetect.flightId());
    url+="&fly=";

    url += (AircraftManager::instance().takeoffDetect.flying()) ? "1" : "0";
    request.setUrl(QUrl(url));
    managerFinishedState = false;
    manager->get(request);

    //qDebug()<<url;
#endif
}

void LiveTracking::managerFinished(QNetworkReply *reply)
{
    reply->deleteLater();
    managerFinishedState = true;
    if (reply->error()) {
        return;
    }
    NetStatsManager::instance().netStats.resetTimeout();
}
