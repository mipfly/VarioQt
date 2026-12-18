#include "Ui/Utils/PixelStr.h"
#include "ThermalFft.h"

#include <QPainter>
#include <QtMath>
#include <cmath>

#include "Avionics/AircraftManager.h"
#include "Avionics/ThermalMap.h"

namespace
{
// Auto-scale never uses a full-scale below this (penalty-weighted m/s). Without
// it, a field with only weak/noise lift would be stretched to full height and
// imply a thermal where there is nothing.
const double MinFullScale = 0.5;
}

ThermalFft::ThermalFft(UiElementDescriptor uiDescriptor, QWidget *parent)
    : BasicUiElement(parent)
{
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(mUiElementDescriptor.with, mUiElementDescriptor.height);

    connect(&mRefresh, &QTimer::timeout, this, [this] { update(); });
    mRefresh.start(500);
    if (FlightDataRouter *router = AircraftManager::instance().aircraft.flightDataRouter())
        connect(router, &FlightDataRouter::sourceResetRequired, this,
                [this](quint64) { mCourseKnown = false; update(); }, Qt::DirectConnection);

    update();
}

void ThermalFft::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    const Aircraft &sourceAircraft = AircraftManager::instance().aircraft;
    using F = FlightDataRouter::Field;
    if (sourceAircraft.available(F::Course)) {
        mLastCourseDeg = sourceAircraft.course().toDegrees();
        mCourseKnown = std::isfinite(mLastCourseDeg);
    }
    if (!sourceAircraft.flightProcessingAllowed() || !sourceAircraft.available(F::Coordinate)
            || !mCourseKnown || ThermalMap::instance().cells().isEmpty()) {
        PixelStr::drawCentered(rect(), "--", painter); return;
    }

    const int w = width();
    const int h = height();

    painter.fillRect(0, 0, w, h, Qt::white);
    painter.setPen(Qt::black);
    if (mUiElementDescriptor.border)
        painter.drawRect(0, 0, w - 1, h - 1);

    const int baseY = h - 1;
    const int cx    = w / 2;

    // Baseline and the "ahead" marker at the centre.
    painter.setPen(QColor(120, 120, 120));
    painter.drawLine(cx, 0, cx, h);
    painter.setPen(QColor(180, 180, 180));
    painter.drawLine(0, baseY, w, baseY);

    Coord me = AircraftManager::instance().aircraft.coord();
    if (!me.isValid())
        return;

    const double courseDeg = mLastCourseDeg;   // last real course, also while stopped

    double sum[Sectors]   = {0.0};
    int    count[Sectors] = {0};

    // Bin every remembered cell by its bearing relative to the current heading,
    // penalising far cells and counting lift only.
    const QList<ThermalCell> &cells = ThermalMap::instance().cells();
    const qint64 now = ThermalMap::instance().elapsedMs();
    for (const ThermalCell &c : cells) {
        if (c.tMs < 0 || c.tMs > now || now - c.tMs > 900000) continue;
        const double d = me.distanceSphere(c.coord).toMeters();
        if (d < 1.0)
            continue;   // essentially "here": no meaningful direction

        double relDeg = me.bearingTo(c.coord) * 180.0 / M_PI - courseDeg;
        while (relDeg < -180.0) relDeg += 360.0;
        while (relDeg >= 180.0) relDeg -= 360.0;

        int idx = (int)((relDeg + 180.0) / 360.0 * Sectors);
        if (idx < 0)        idx = 0;
        if (idx >= Sectors) idx = Sectors - 1;

        const double lift    = c.climb > 0.0f ? c.climb : 0.0;   // lift only
        const double penalty = 500.0 / (500.0 + d);              // inverse, ~500 m

        sum[idx]   += lift * penalty;
        count[idx] += 1;
    }

    // Per-bar distance-penalised mean, auto-scaled to the strongest bar.
    double bar[Sectors];
    double maxBar = 0.0;
    for (int i = 0; i < Sectors; i++) {
        bar[i] = count[i] ? sum[i] / count[i] : 0.0;
        if (bar[i] > maxBar) maxBar = bar[i];
    }
    if (maxBar <= 0.0)
        return;   // nothing worth returning to yet

    // Floor the full-scale: a weak/noise-only field then renders short instead
    // of being stretched to full height.
    const double scale = maxBar > MinFullScale ? maxBar : MinFullScale;

    const double barW    = (double)w / Sectors;
    const int    usableH = h - 3;

    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::black);
    for (int i = 0; i < Sectors; i++) {
        if (bar[i] <= 0.0)
            continue;
        const int bh = (int)(bar[i] / scale * usableH);
        const int x  = (int)(i * barW);
        int bw = (int)(barW);
        if (bw < 1) bw = 1;
        painter.drawRect(x, baseY - bh, bw, bh);
    }
}
