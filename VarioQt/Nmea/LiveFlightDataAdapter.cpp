#include "LiveFlightDataAdapter.h"
void connectLiveFlightData(NmeaParser &p, FlightDataRouter &r)
{
    using R = FlightDataRouter;
    if (!p.bindFlightRouter(r)) return;
    Q_ASSERT(p.thread() == r.thread());
    QObject::connect(&p, &NmeaParser::fixDataGood, &r, [&p, &r]() {
        r.noteLiveGpsReceipt(p.deliveryToken());
    }, Qt::DirectConnection);
    QObject::connect(&p, &NmeaParser::flightFieldUnavailable, &r, [&p, &r](int field) {
        if (field < 0 || field >= 12) return;
        R::Delivery d; d.field = static_cast<R::Field>(field);
        r.submit(p.deliveryToken(), d);
    }, Qt::DirectConnection);
    QObject::connect(&p, &NmeaParser::fixCoordonateReceived, &r, [&p, &r](Coord value) {
        R::Delivery d; d.field = R::Field::Coordinate; d.available = true; d.valid = true;
        // Only processGGA emits this signal, after its own positive quality and
        // position checks. Preserve its existing RMC/altitude prerequisites.
        d.navigationFixValid = true;
        d.coordinate = value;
        r.submit(p.deliveryToken(), d);
    }, Qt::DirectConnection);
    QObject::connect(&p, &NmeaParser::fixSpeedReceived, &r, [&p, &r](Speed value) {
        R::Delivery d; d.field = R::Field::GroundSpeed; d.available = true; d.valid = true;
        d.speed = value;
        r.submit(p.deliveryToken(), d);
    }, Qt::DirectConnection);
    QObject::connect(&p, &NmeaParser::fixCourseReceived, &r, [&p, &r](Angle value) {
        R::Delivery d; d.field = R::Field::Course; d.available = true; d.valid = true;
        d.course = value;
        r.submit(p.deliveryToken(), d);
    }, Qt::DirectConnection);
    // Legacy parser declares (Angle, Speed) but emits numerical (speed, course).
    // Preserve those values, then expose a correctly typed (Speed, Angle) pair.
    QObject::connect(&p, &NmeaParser::fixSpeedCourseReceived, &r, [&p, &r](Angle speed, Speed course) {
        R::Delivery d; d.field = R::Field::SpeedCourse; d.available = true; d.valid = true;
        d.speed = Speed(speed.value()); d.course = Angle(course.value());
        r.submit(p.deliveryToken(), d);
    }, Qt::DirectConnection);
    QObject::connect(&p, &NmeaParser::fixHeightReceived, &r, [&p, &r](Height value) {
        R::Delivery d; d.field = R::Field::GpsAltitude; d.available = true; d.valid = true;
        d.height = value;
        r.submit(p.deliveryToken(), d);
    }, Qt::DirectConnection);
    QObject::connect(&p, &NmeaParser::varioMslHeightChanged, &r, [&p, &r](Height value) {
        R::Delivery d; d.field = R::Field::BarometricAltitude; d.available = true; d.valid = true;
        d.height = value;
        r.submit(p.deliveryToken(), d);
    }, Qt::DirectConnection);
    QObject::connect(&p, &NmeaParser::varioVerticalSpeedChanged, &r, [&p, &r](Speed value) {
        R::Delivery d; d.field = R::Field::VerticalSpeed; d.available = true; d.valid = true;
        d.speed = value;
        r.submit(p.deliveryToken(), d);
    }, Qt::DirectConnection);
    QObject::connect(&p, &NmeaParser::fixSignalGood, &r, [&p, &r](bool value) {
        R::Delivery d; d.field = R::Field::Fix; d.available = true; d.valid = true;
        d.valid = value;
        r.submit(p.deliveryToken(), d);
    }, Qt::DirectConnection);
    QObject::connect(&p, &NmeaParser::fixDateTimeStrReceived, &r, [&p, &r](QString date, QString time) {
        R::Delivery d; d.field = R::Field::Utc; d.available = true; d.valid = true;
        d.dateText = date; d.timeText = time;
        QDate day = QDate::fromString(date, "ddMMyy");
        if (day.isValid()) day = day.addYears(100);
        QTime clock = QTime::fromString(time, "HHmmss.z");
        if (!clock.isValid()) clock = QTime::fromString(time, "HHmmss");
        d.utc = QDateTime(day, clock, Qt::UTC);
        r.submit(p.deliveryToken(), d);
    }, Qt::DirectConnection);
    QObject::connect(&p, &NmeaParser::varioDinamicPressureChanged, &r, [&p, &r](float value) {
        R::Delivery d; d.field = R::Field::DynamicPressure; d.available = true; d.valid = true;
        d.scalar = value;
        r.submit(p.deliveryToken(), d);
    }, Qt::DirectConnection);
    QObject::connect(&p, &NmeaParser::fixHdopReceived, &r, [&p, &r](float value) {
        R::Delivery d; d.field = R::Field::Hdop; d.available = true; d.valid = true;
        d.scalar = value;
        r.submit(p.deliveryToken(), d);
    }, Qt::DirectConnection);
    QObject::connect(&p, &NmeaParser::fixGeoidSeparationReceived, &r, [&p, &r](float value) {
        R::Delivery d; d.field = R::Field::Geoid; d.available = true; d.valid = true;
        d.scalar = value;
        r.submit(p.deliveryToken(), d);
    }, Qt::DirectConnection);
}
