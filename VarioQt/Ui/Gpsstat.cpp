#include "Gpsstat.h"

#include <QPainter>
#include <QStringList>
#include <QDebug>

#include "Utils/PixelStr.h"
#include "Nmea/NmeaParserManager.h"

GpsStat::GpsStat(UiElementDescriptor uiDescriptor, QWidget *parent)
    : BasicUiElement(parent)
{
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(300, 400);  // Fixed size as specified

    // Layout parameters
    mFontSize = 14;
    mBarHeight = 16;
    mBarSpacing = 2;
    mLabelWidth = 70;    // Width for "GPS01-T " label
    mMaxBarWidth = 220;  // Remaining width for signal bar

    // Initialize fix status
    mFixType = "---";
    mFixQuality = "---";
    mHdop = 0.0f;
    mPdop = 0.0f;
    mVdop = 0.0f;
}

void GpsStat::showEvent(QShowEvent *event)
{
    BasicUiElement::showEvent(event);

    // Connect to NMEA message stream when widget becomes visible
    connect(&NmeaParserManager::instance().parser,
            &NmeaParser::gpsMessageReceivedInternal,
            this,
            &GpsStat::parseGpsMessage);
}

void GpsStat::hideEvent(QHideEvent *event)
{
    BasicUiElement::hideEvent(event);

    // Disconnect when widget is hidden to save processing
    disconnect(&NmeaParserManager::instance().parser,
               &NmeaParser::gpsMessageReceivedInternal,
               this,
               &GpsStat::parseGpsMessage);
}

void GpsStat::parseGpsMessage(const QString &msg)
{
    bool needsUpdate = false;

    // Parse different satellite systems
    if (msg.startsWith("$GPGSV") || msg.startsWith("$GNGSV")) {
        needsUpdate = parseGSV(msg, "GPS");
    }
    else if (msg.startsWith("$GLGSV")) {
        needsUpdate = parseGSV(msg, "GLA");  // GLONASS
    }
    else if (msg.startsWith("$GAGSV")) {
        needsUpdate = parseGSV(msg, "GAL");  // Galileo
    }
    else if (msg.startsWith("$GBGSV")) {
        needsUpdate = parseGSV(msg, "BDS");  // BeiDou
    }
    else if (msg.startsWith("$GNGGA") || msg.startsWith("$GPGGA")) {
        parseGGA(msg);
        needsUpdate = true;
    }
    else if (msg.startsWith("$GNGSA") || msg.startsWith("$GPGSA")) {
        parseGSA(msg);
        needsUpdate = true;
    }

    // Only repaint when we have a complete, consistent data set
    if (needsUpdate)
        update();
}

bool GpsStat::parseGSV(const QString &msg, const QString &system)
{
    QStringList tokens = msg.split(",");

    if (tokens.length() < 4) return false;

    // GSV format: $GPGSV,total_msgs,msg_num,total_sats,sat1_prn,sat1_elev,sat1_azim,sat1_snr,...
    int totalMsgs = tokens.at(1).toInt();
    int msgNum = tokens.at(2).toInt();

    // Do NOT clear mSatellites on msgNum==1 — it causes the display to wipe N satellites
    // and only have 4 replacements until subsequent messages arrive. Instead, we just
    // overwrite by unique key; satellites that vanish from the sky will be reported
    // with SNR=0 by the module and are already filtered out in drawSatelliteBars.

    // Parse satellite data (up to 4 satellites per GSV message)
    for (int sat = 0; sat < 4; sat++) {
        int baseIdx = 4 + (sat * 4);

        if (baseIdx >= tokens.length()) break;
        if (tokens.at(baseIdx).isEmpty()) continue;

        int prn = tokens.at(baseIdx).toInt();
        int snr = 0;

        // SNR is at baseIdx + 3
        if (baseIdx + 3 < tokens.length() && !tokens.at(baseIdx + 3).isEmpty()) {
            QString snrStr = tokens.at(baseIdx + 3);
            // Remove checksum if present (on last field)
            int asteriskPos = snrStr.indexOf('*');
            if (asteriskPos != -1) {
                snrStr = snrStr.left(asteriskPos);
            }
            snr = snrStr.toInt();
        }

        // Create unique ID: system offset + prn
        int systemOffset = 0;
        if (system == "GLA") systemOffset = 1000;
        else if (system == "GAL") systemOffset = 2000;
        else if (system == "BDS") systemOffset = 3000;

        int uniqueId = systemOffset + prn;

        SatelliteInfo info;
        info.prn = prn;
        info.snr = snr;
        info.system = system;
        info.tracked = (snr > 0);

        mSatellites[uniqueId] = info;
    }

    // Signal repaint only when the full sequence has arrived
    return (msgNum == totalMsgs);
}

void GpsStat::parseGGA(const QString &msg)
{
    QStringList tokens = msg.split(",");
    if (tokens.length() < 9) return;

    // Field 6: Fix quality (0=invalid, 1=GPS, 2=DGPS, 4=RTK Fix, 5=RTK Float)
    if (!tokens.at(6).isEmpty()) {
        int quality = tokens.at(6).toInt();
        switch(quality) {
        case 0: mFixQuality = "NO FIX"; break;
        case 1: mFixQuality = "GPS"; break;
        case 2: mFixQuality = "DGPS"; break;
        case 4: mFixQuality = "RTK FIX"; break;
        case 5: mFixQuality = "RTK FLT"; break;
        default: mFixQuality = "GPS"; break;
        }
    }

    // Field 8: HDOP
    if (tokens.length() > 8 && !tokens.at(8).isEmpty()) {
        mHdop = tokens.at(8).toFloat();
    }
}

void GpsStat::parseGSA(const QString &msg)
{
    QStringList tokens = msg.split(",");
    if (tokens.length() < 17) return;

    // Field 2: Fix type (1=no fix, 2=2D, 3=3D)
    if (!tokens.at(2).isEmpty()) {
        int fixType = tokens.at(2).toInt();
        switch(fixType) {
        case 1: mFixType = "NO FIX"; break;
        case 2: mFixType = "2D"; break;
        case 3: mFixType = "3D"; break;
        default: mFixType = "---"; break;
        }
    }

    // Field 15: PDOP
    if (!tokens.at(15).isEmpty()) {
        mPdop = tokens.at(15).toFloat();
    }

    // Field 16: HDOP
    if (!tokens.at(16).isEmpty()) {
        mHdop = tokens.at(16).toFloat();
    }

    // Field 17: VDOP (may have checksum)
    if (tokens.length() > 17 && !tokens.at(17).isEmpty()) {
        QString vdopStr = tokens.at(17);
        int asteriskPos = vdopStr.indexOf('*');
        if (asteriskPos != -1) {
            vdopStr = vdopStr.left(asteriskPos);
        }
        mVdop = vdopStr.toFloat();
    }
}

void GpsStat::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.fillRect(rect(), Qt::white);

    // Draw title
    PixelStr::drawStr(width() / 2, 5, "GPS STATUS", 14, painter, Qt::AlignHCenter);

    drawSatelliteBars(painter);
    drawFixStatus(painter);
}

void GpsStat::drawSatelliteBars(QPainter &painter)
{
    int yOffset = 25;  // Start below title

    // Calculate how many satellites we can display (leave room for fix status)
    int maxVisible = (height() - yOffset - 50) / (mBarHeight + mBarSpacing);

    // Collect satellites with a valid signal only — zero-SNR entries are not useful to display
    QList<SatelliteInfo> sortedSats;
    for (const SatelliteInfo &sat : mSatellites) {
        if (sat.snr > 0)
            sortedSats.append(sat);
    }

    // If we have more satellites than visible slots, drop the weakest ones first
    if (sortedSats.size() > maxVisible) {
        std::sort(sortedSats.begin(), sortedSats.end(),
                  [](const SatelliteInfo &a, const SatelliteInfo &b) {
                      return a.snr > b.snr;  // Descending SNR — keep strongest
                  });
        sortedSats = sortedSats.mid(0, maxVisible);
    }

    // Sort remaining satellites by system then PRN for consistent display
    std::sort(sortedSats.begin(), sortedSats.end(),
              [](const SatelliteInfo &a, const SatelliteInfo &b) {
                  if (a.system != b.system) {
                      // Order: GPS, GLA, GAL, BDS
                      QStringList order = {"GPS", "GLA", "GAL", "BDS"};
                      return order.indexOf(a.system) < order.indexOf(b.system);
                  }
                  return a.prn < b.prn;
              });

    int displayed = 0;

    for (const SatelliteInfo &sat : sortedSats) {

        int y = yOffset + displayed * (mBarHeight + mBarSpacing);

        // Format label: "GPS01-T" or "GPS01-N" (T=tracked, N=not tracked)
        QString label = QString("%1%2-%3")
                            .arg(sat.system)
                            .arg(sat.prn, 2, 10, QChar('0'))
                            .arg(sat.tracked ? "T" : "N");

        // Draw label
        PixelStr::drawStr(5, y, label, mFontSize, painter, Qt::AlignLeft);

        // Calculate bar width based on SNR (0-65 range, typical good signal is 30+)
        int barWidth = 0;
        if (sat.snr > 0) {
            barWidth = (sat.snr * mMaxBarWidth) / 65;
            if (barWidth > mMaxBarWidth) barWidth = mMaxBarWidth;
        }

        // Draw signal strength bar
        int barX = 5 + mLabelWidth;
        int barY = y + 2;

        // Draw bar background (outline)
        painter.setPen(QPen(Qt::black, 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(barX, barY, mMaxBarWidth, mBarHeight - 4);

        // Draw threshold lines for signal strength discrimination
        // Weak (< 20), Fair (20-30), Good (30-40), Excellent (> 40)
        painter.setPen(QPen(Qt::black, 1, Qt::DotLine));
        int threshold20 = barX + (20 * mMaxBarWidth) / 65;
        int threshold30 = barX + (30 * mMaxBarWidth) / 65;
        int threshold40 = barX + (40 * mMaxBarWidth) / 65;
        painter.drawLine(threshold20, barY, threshold20, barY + mBarHeight - 4);
        painter.drawLine(threshold30, barY, threshold30, barY + mBarHeight - 4);
        painter.drawLine(threshold40, barY, threshold40, barY + mBarHeight - 4);

        // Reset to solid pen
        painter.setPen(QPen(Qt::black, 1));

        // Draw filled bar for signal strength
        if (barWidth > 0) {
            painter.setBrush(Qt::black);
            painter.drawRect(barX + 1, barY + 1, barWidth - 2, mBarHeight - 6);
            painter.setBrush(Qt::NoBrush);
        }

        displayed++;
    }

    // If no satellites, show message
    if (sortedSats.isEmpty()) {
        PixelStr::drawStr(width() / 2, height() / 2,
                          "No satellites", mFontSize, painter, Qt::AlignHCenter);
    }
}

void GpsStat::drawFixStatus(QPainter &painter)
{
    // Draw fix status at bottom
    int statusY = height() - 35;

    QString statusLine1 = QString("Fix: %1 %2").arg(mFixType).arg(mFixQuality);
    QString statusLine2 = QString("HDOP:%1 PDOP:%2")
                              .arg(mHdop, 0, 'f', 1)
                              .arg(mPdop, 0, 'f', 1);

    PixelStr::drawStr(5, statusY, statusLine1, mFontSize, painter, Qt::AlignLeft);
    PixelStr::drawStr(5, statusY + 16, statusLine2, mFontSize, painter, Qt::AlignLeft);
}
