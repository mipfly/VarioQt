#include "GpsStatView.h"

#include <QPainter>
#include <algorithm>

#include "Utils/PixelStr.h"
#include "Utils/ChamferUtils.h"

namespace {

const int FontSize = 14;
const int RowsTop = 42;      // below title and counters
const int RowPitch = 17;
const int BarHeight = 12;
const int StatusReserve = 40;
const int UsedX = 55;        // "U" column, right of the widest label
const int BarX = 69;
const int ValueWidth = 24;   // numeric C/N0
const int FullScale = 65;

// Display order of the constellations, independent of the state's own enum.
int rank(SatelliteState::System system)
{
    using System = SatelliteState::System;
    switch (system) {
    case System::Gps: return 0;
    case System::Galileo: return 1;
    case System::Glonass: return 2;
    case System::BeiDou: return 3;
    case System::Sbas: return 4;
    case System::Qzss: return 5;
    case System::NavIc: return 6;
    }
    return 7;
}

bool inDisplayOrder(const SatelliteState::Satellite &a, const SatelliteState::Satellite &b)
{
    const int left = rank(a.id.system), right = rank(b.id.system);
    return left != right ? left < right : a.id.number < b.id.number;
}

QString count(bool known, int value) { return known ? QString::number(value) : QString("--"); }
QString dop(double value) { return value < 0 ? QString("--") : QString::number(value, 'f', 1); }

QString fixType(int type)
{
    switch (type) {
    case 1: return "NO FIX";
    case 2: return "2D";
    case 3: return "3D";
    default: return "--";
    }
}

QString quality(int value)
{
    switch (value) {
    case 0: return "NO FIX";
    case 1: return "GPS";
    case 2: return "DGPS";
    case 4: return "RTK FIX";
    case 5: return "RTK FLT";
    case 6: return "DR";
    default: return "--";
    }
}

} // namespace

GpsStatView::Layout GpsStatView::layout(const QSize &size)
{
    Layout result;
    result.columns = size.width() > size.height() ? 2 : 1;
    result.rows = qMax(1, (size.height() - RowsTop - StatusReserve) / RowPitch);
    result.capacity = result.rows * result.columns;
    return result;
}

QVector<SatelliteState::Satellite> GpsStatView::rows(const SatelliteState::Snapshot &state,
                                                     int capacity)
{
    QVector<SatelliteState::Satellite> result;
    for (const SatelliteState::Satellite &satellite : state.satellites)
        if (satellite.cn0 > 0) result.append(satellite);
    // Equal signals at the cut-off are decided by display order.
    std::sort(result.begin(), result.end(),
              [](const SatelliteState::Satellite &a, const SatelliteState::Satellite &b) {
                  return a.cn0 != b.cn0 ? a.cn0 > b.cn0 : inDisplayOrder(a, b);
              });
    if (result.size() > capacity) result.resize(qMax(0, capacity));
    std::sort(result.begin(), result.end(), inDisplayOrder);
    return result;
}

void GpsStatView::paint(QPainter &painter, const QSize &size, const QPoint &position,
                        bool landscape, const SatelliteState::Snapshot &state)
{
    const int width = size.width(), height = size.height();
    painter.fillRect(0, 0, width, height, Qt::white);
    painter.setPen(QPen(Qt::black, 1));
    painter.setBrush(Qt::NoBrush);

    PixelStr::drawStr(width / 2, 5, "GPS STATUS", FontSize, painter, Qt::AlignHCenter);
    const QString used = count(state.usageKnown, state.used)
            + (state.usageKnown && state.usageTruncated ? "+" : "");
    PixelStr::drawStr(width / 2, 23, QString("VIEW %1   SIGNAL %2   USED %3")
                          .arg(count(state.viewKnown, state.view))
                          .arg(count(state.viewKnown, state.signal))
                          .arg(used), FontSize, painter, Qt::AlignHCenter);

    const Layout page = layout(size);
    const QVector<SatelliteState::Satellite> listed = rows(state, page.capacity);
    const int shown = listed.size();
    const int colWidth = width / page.columns;
    const int span = colWidth - BarX - ValueWidth - 8;
    const int perColumn = qMax(1, qMin(page.rows, (shown + page.columns - 1) / page.columns));

    for (int i = 0; i < shown; ++i) {
        const SatelliteState::Satellite &satellite = listed.at(i);
        const int left = (i / perColumn) * colWidth + 5;
        const int y = RowsTop + (i % perColumn) * RowPitch;

        PixelStr::drawStr(left, y, SatelliteState::label(satellite.id), FontSize, painter);
        if (satellite.usage == SatelliteState::Usage::Used)
            PixelStr::drawStr(left + UsedX, y, "U", FontSize, painter);

        const int barX = left + BarX, barY = y + 1;
        painter.setPen(QPen(Qt::black, 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(barX, barY, span, BarHeight);
        painter.setPen(QPen(Qt::black, 1, Qt::DotLine));
        for (const int mark : {20, 30, 40})
            painter.drawLine(barX + mark * span / FullScale, barY,
                             barX + mark * span / FullScale, barY + BarHeight);
        painter.setPen(QPen(Qt::black, 1));
        const int fill = qMax(1, qMin(satellite.cn0, FullScale) * span / FullScale);
        painter.fillRect(barX + 1, barY + 2, qMax(1, fill - 1), BarHeight - 3, Qt::black);

        PixelStr::drawStr(left + colWidth - 8, y, QString::number(satellite.cn0), FontSize,
                          painter, Qt::AlignRight);
    }

    if (shown == 0) {
        const char *text = !state.viewKnown ? "No GNSS data"
                         : state.view == 0 ? "No satellites" : "No signal";
        PixelStr::drawStr(width / 2, height / 2, text, FontSize, painter, Qt::AlignHCenter);
    }

    const int statusY = height - 35;
    int x = 5;
    const QVector<LocalChamfer> chamfers = ChamferUtils::computeLocalChamfers(
            position.x(), position.y(), width, height, landscape);
    if (!chamfers.isEmpty())
        x = qMax(x, ChamferUtils::minLeftX(chamfers, statusY, 32, height));

    const bool noFix = state.fixType == 1 && state.quality == 0; // say it once
    PixelStr::drawStr(x, statusY, noFix ? QString("Fix: NO FIX")
                          : QString("Fix: %1 %2").arg(fixType(state.fixType), quality(state.quality)),
                      FontSize, painter);
    PixelStr::drawStr(x, statusY + 16, QString("HDOP:%1 PDOP:%2").arg(dop(state.hdop),
                          dop(state.pdop)), FontSize, painter);
    if (state.signal > shown)
        PixelStr::drawStr(width - 5, statusY, QString("+%1 more").arg(state.signal - shown),
                          FontSize, painter, Qt::AlignRight);
}
