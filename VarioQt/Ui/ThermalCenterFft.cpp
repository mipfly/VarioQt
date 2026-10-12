#include "ThermalCenterFft.h"

#include <QPainter>
#include <QVector>
#include <QtMath>

#include "Avionics/AircraftManager.h"
#include "Avionics/ThermalMap.h"
#include "Avionics/WindManager.h"
#include "Application/ApplicationManager.h"

namespace
{
// Same auto-scale floor idea as ThermalFft: a weak/noise field stays short.
const double MinFullScale = 0.5;
}

ThermalCenterFft::ThermalCenterFft(UiElementDescriptor uiDescriptor, QWidget *parent)
    : BasicUiElement(parent)
{
    connect(&FlightDataRouter::instance(), &FlightDataRouter::sourceStateInvalidated,
            this, [this](quint64) { mWindFx = mWindFy = 0; mWindInit = false; update(); }, Qt::DirectConnection);
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(mUiElementDescriptor.with, mUiElementDescriptor.height);

    // Faster than the memory band: it swings with the turn while centering.
    connect(&mRefresh, &QTimer::timeout, this, [this] { update(); });
    mRefresh.start(250);

    update();
}

void ThermalCenterFft::paintEvent(QPaintEvent *event)
{
    const Aircraft &sourceAircraft = AircraftManager::instance().aircraft;
    if (!sourceAircraft.legacyFlightOutputsAllowed()) {
        QPainter unavailable(this); unavailable.drawText(rect(), Qt::AlignCenter, "--"); return;
    }
    if (sourceAircraft.sourceStateWasReset() &&
        (!sourceAircraft.available(FlightDataRouter::Field::Course) || !sourceAircraft.available(FlightDataRouter::Field::Coordinate)
         || (ApplicationManager::instance().termalCenteringUiSettings.windCompensation() && !WindManager::instance().available()))) {
        QPainter unavailable(this); unavailable.drawText(rect(), Qt::AlignCenter, "--"); return;
    }
    Q_UNUSED(event)
    QPainter painter(this);

    const int w = width();
    const int h = height();

    painter.fillRect(0, 0, w, h, Qt::white);
    painter.setPen(Qt::black);
    if (mUiElementDescriptor.border)
        painter.drawRect(0, 0, w - 1, h - 1);

    const int baseY = h - 1;
    const int cx    = w / 2;

    painter.setPen(QColor(120, 120, 120));
    painter.drawLine(cx, 0, cx, h);   // "ahead" marker

    Coord me = AircraftManager::instance().aircraft.coord();
    if (!me.isValid())
        return;

    const double courseDeg = AircraftManager::instance().aircraft.course().toDegrees();

    // Air flows toward windDir + 180 deg (windDir is the meteorological "from").
    const bool windComp = ApplicationManager::instance().termalCenteringUiSettings.windCompensation();

    // Ease the wind used for advection (as a vector) so a new estimate doesn't
    // snap the whole band to a new position.
    {
        const double ws = WindManager::instance().windSpeed().value();
        const double fb = WindManager::instance().windDir().toRadians() + M_PI;
        const double fx = ws * cos(fb), fy = ws * sin(fb);
        if(!mWindInit) { mWindFx = fx; mWindFy = fy; mWindInit = true; }
        else { const double a = 0.12; mWindFx += a*(fx-mWindFx); mWindFy += a*(fy-mWindFy); }
    }
    const double windSpeed   = sqrt(mWindFx*mWindFx + mWindFy*mWindFy); // m/s (smoothed)
    const double flowBearing = atan2(mWindFy, mWindFx);                 // rad (smoothed)

    double sum[Sectors]   = {0.0};
    int    count[Sectors] = {0};

    const qint64 now = ThermalMap::instance().elapsedMs();
    const QList<RawSample> &raw = ThermalMap::instance().rawSamples();
    for (const RawSample &s : raw) {
        // Advect this fix downwind by its own age: where that air (and its lift)
        // is now, relative to me. In calm air this is a no-op.
        const double ageSec = (now - s.tMs) / 1000.0;
        Coord adv = s.coord;
        if (windComp && windSpeed > 0.0 && ageSec > 0.0)
            adv.translateTo(windSpeed * ageSec, flowBearing);

        const double d = me.distanceSphere(adv).toMeters();
        if (d < 1.0)
            continue;

        double relDeg = me.bearingTo(adv) * 180.0 / M_PI - courseDeg;
        while (relDeg < -180.0) relDeg += 360.0;
        while (relDeg >= 180.0) relDeg -= 360.0;

        int idx = (int)(relDeg + 180.0);   // one bar per degree
        if (idx < 0)        idx = 0;
        if (idx >= Sectors) idx = Sectors - 1;

        const double lift    = s.climb > 0.0f ? s.climb : 0.0;
        const double penalty = 500.0 / (500.0 + d);

        sum[idx]   += lift * penalty;
        count[idx] += 1;
    }

    double bar[Sectors];
    double maxBar = 0.0;
    for (int i = 0; i < Sectors; i++) {
        bar[i] = count[i] ? sum[i] / count[i] : 0.0;
        if (bar[i] > maxBar) maxBar = bar[i];
    }
    if (maxBar <= 0.0)
        return;

    const double scale   = maxBar > MinFullScale ? maxBar : MinFullScale;
    const int    usableH = h - 3;

    // 360 degree-bins into w pixel columns: keep the strongest per column.
    QVector<int> colH(w, 0);
    for (int i = 0; i < Sectors; i++) {
        if (bar[i] <= 0.0)
            continue;
        int x = (int)((double)i * w / Sectors);
        if (x < 0) x = 0;
        if (x >= w) x = w - 1;
        int bh = (int)(bar[i] / scale * usableH);
        if (bh > colH[x]) colH[x] = bh;
    }

    painter.setPen(QColor(0, 0, 0));
    for (int x = 0; x < w; x++) {
        if (colH[x] > 0)
            painter.drawLine(x, baseY - colH[x], x, baseY);
    }
}
