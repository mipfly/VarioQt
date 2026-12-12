/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "TrafficList.h"

#include <QPainter>
#include <algorithm>

#include "Ui/Utils/PixelStr.h"
#include "Ui/Utils/DisplayColors.h"
#include "Avionics/AircraftManager.h"
#include "DataSources/FanetPlusManager.h"

namespace {

const int TextSize = 16;        // a PixelStr face
const int LineHeight = 19;
const int RowHeight = 2 * LineHeight + 4;

QString distanceText(double meters)
{
    if(meters < 0)
        return QStringLiteral("--");
    if(meters < 1000)
        return QString::number(qRound(meters)) + " m";
    return QString::number(meters / 1000.0, 'f', meters < 10000 ? 2 : 1) + " km";
}

}

TrafficList::TrafficList(UiElementDescriptor uiDescriptor, QWidget *parent)
    : BasicUiElement(parent)
{
    move(uiDescriptor.possition);
    resize(uiDescriptor.with, uiDescriptor.height);

    connect(&mUpdateTimer, &QTimer::timeout, this, [this]() { update(); });
    mUpdateTimer.start(1000);
}

void TrafficList::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setPen(Qt::black);
    const int right = width() - 3;

    const Coord own = AircraftManager::instance().aircraft.coord();
    const bool ownFix = own.getLat().toDouble() != 0 || own.getLon().toDouble() != 0;

    QList<FanetPlusCraft> crafts = FanetPlusManager::instance().trackedCrafts();
    // A fixed order keeps a row in place while the numbers change.
    std::sort(crafts.begin(), crafts.end(),
              [](const FanetPlusCraft &a, const FanetPlusCraft &b) {
        if(a.source() != b.source())
            return a.source() > b.source();     // ADS-L first
        return a.address() < b.address();
    });

    // Header
    PixelStr::drawStr(3, 2, QString("Traffic: %1").arg(crafts.count()), TextSize, painter);
    if(!ownFix)
        painter.setPen(DisplayColors::alertColor());
    PixelStr::drawStr(right, 2, ownFix ? QStringLiteral("GPS ok") : QStringLiteral("no GPS fix"),
                      TextSize, painter, Qt::AlignRight);
    painter.setPen(Qt::black);
    painter.drawLine(0, LineHeight + 2, width(), LineHeight + 2);

    if(crafts.isEmpty())
    {
        PixelStr::drawStr(width() / 2, LineHeight + 12, QStringLiteral("nothing received"),
                          TextSize, painter, Qt::AlignHCenter);
        return;
    }

    const QTime now = QTime::currentTime();
    int y = LineHeight + 6;
    for(const FanetPlusCraft &craft : crafts)
    {
        if(y + RowHeight > height())
            break;

        const QString source = craft.source() == FanetPlusCraft::SourceAdsl ? "A"
                             : craft.source() == FanetPlusCraft::SourceFanet ? "F" : "?";
        QString line1 = source + " " + QString("%1").arg(craft.address(), 6, 16, QChar('0')).toUpper();
        if(craft.needsHelp())
            line1 += "  HELP";
        else if(!craft.name().isEmpty())
            line1 += "  " + craft.name().left(12);
        PixelStr::drawStr(3, y, line1, TextSize, painter);

        const double distance = ownFix ? own.distanceSphere(craft.coord()).toMeters() : -1;
        PixelStr::drawStr(right, y, distanceText(distance), TextSize, painter, Qt::AlignRight);

        // Line 2: signal and age on the left, range-test numbers on the right.
        QString signal = craft.rssi() != FanetPlusCraft::NoSignal
                ? QString::number(craft.rssi()) + " dBm" : QStringLiteral("-- dBm");
        // SNR only where there is room for it (portrait width).
        if(craft.snr() != FanetPlusCraft::NoSignal && width() >= 280)
            signal += "  snr " + QString::number(craft.snr());
        PixelStr::drawStr(3, y + LineHeight, signal, TextSize, painter);

        const int age = qMax(0, craft.lastInfo().secsTo(now));
        const QString ageText = QString::number(age) + " s";
        const int ageX = 3 + PixelStr::strWidth(signal, TextSize) + 8;
        if(age > 10)
            painter.setPen(DisplayColors::alertColor());
        PixelStr::drawStr(ageX, y + LineHeight, ageText, TextSize, painter);
        painter.setPen(Qt::black);

        PixelStr::drawStr(right, y + LineHeight,
                          "max " + distanceText(craft.maxDistance())
                          + " n" + QString::number(craft.packets()),
                          TextSize, painter, Qt::AlignRight);

        y += RowHeight;
        painter.drawLine(0, y - 3, width(), y - 3);
    }
}
