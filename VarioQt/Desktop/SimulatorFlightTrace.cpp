#include "SimulatorFlightInput.h"
#include "Avionics/FlightDataRouter.h"
#include "Avionics/AircraftManager.h"
#include <QTimer>
#include <QDebug>
#include <memory>

void observeSimulatorFlightInput(QObject *owner, FlightDataRouter *router) {
    // Explicit diagnostics only, attached after the application graph initializes.
    if (!qEnvironmentVariableIsSet("VARIOQT_SIM_FLIGHT_TRACE")) return;
    QPointer<FlightDataRouter> watched(router);
    QTimer::singleShot(0, owner, [owner,watched] {
        if (!watched) return;
        auto router = watched.data();
        struct State { quint64 qualified=0,rejected=0; double altitude=0,kmh=0,vs=0,heading=0;
            LiveGpsObservation last; };
        auto state = std::make_shared<State>();
        QObject::connect(router,&FlightDataRouter::livePositionObserved,owner,[state](LiveGpsObservation o) {
            state->last=o;
            if (o.status==LiveGpsObservation::Status::Qualified) ++state->qualified; else ++state->rejected;
        });
        QObject::connect(router,&FlightDataRouter::fixHeightReceived,owner,[state](Height h){state->altitude=h.value();});
        QObject::connect(router,&FlightDataRouter::fixSpeedReceived,owner,[state](Speed s){state->kmh=s.toKilometersPerHour();});
        QObject::connect(router,&FlightDataRouter::varioVerticalSpeedChanged,owner,[state](Speed s){state->vs=s.value();});
        QObject::connect(router,&FlightDataRouter::fixCourseReceived,owner,[state](Angle a){state->heading=a.toDegrees();});
        auto &detector=AircraftManager::instance().takeoffDetect;
        QObject::connect(&detector,&TakeoffDetect::takeoff,owner,[]{qInfo()<<"SIM_FLIGHT_TAKEOFF";});
        QObject::connect(&detector,&TakeoffDetect::landed,owner,[]{qInfo()<<"SIM_FLIGHT_LANDED";});
        auto timer=new QTimer(owner);
        QObject::connect(timer,&QTimer::timeout,owner,[state,watched] {
            if (!watched) return;
            auto router = watched.data();
            qInfo().nospace()<<"SIM_FLIGHT_STATE qualified="<<state->qualified<<" rejected="<<state->rejected
                <<" generation="<<state->last.source.generation<<" receipt="<<state->last.source.receipt
                <<" observation="<<state->last.observationId<<" fix_ms="<<state->last.fixSequenceTimeMs
                <<" lat="<<state->last.latitudeDegrees<<" lon="<<state->last.longitudeDegrees
                <<" gps_m="<<state->altitude<<" kmh="<<state->kmh<<" vs="<<state->vs<<" heading="<<state->heading
                <<" fix_available="<<router->available(FlightDataRouter::Field::Fix)
                <<" flying="<<AircraftManager::instance().takeoffDetect.flying();
        });
        timer->start(1000);
    });
}
