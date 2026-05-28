#ifndef GPSSTAT_H
#define GPSSTAT_H

#include <QWidget>
#include <QMap>
#include <QString>
#include "BasicUiElement.h"
#include "Utils/UiElementDescriptor.h"

struct SatelliteInfo {
    int prn;           // Satellite PRN number
    int snr;           // Signal-to-Noise Ratio (0-99)
    QString system;    // "GPS", "GLA", "GAL", "BDS"
    bool tracked;      // Whether satellite is being tracked

    SatelliteInfo() : prn(0), snr(0), system(""), tracked(false) {}
};

class GpsStat : public BasicUiElement
{
    Q_OBJECT
public:
    explicit GpsStat(UiElementDescriptor uiDescriptor, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private slots:
    void parseGpsMessage(const QString &msg);

private:
    bool parseGSV(const QString &msg, const QString &system);
    void parseGGA(const QString &msg);
    void parseGSA(const QString &msg);
    void drawSatelliteBars(QPainter &painter);
    void drawFixStatus(QPainter &painter);

    QMap<int, SatelliteInfo> mSatellites;  // Key: unique sat ID (prn + system offset)

    int mFontSize;
    int mBarHeight;
    int mBarSpacing;
    int mMaxBarWidth;
    int mLabelWidth;

    // Fix status information
    QString mFixType;      // "2D", "3D", "NO FIX"
    QString mFixQuality;   // "GPS", "DGPS", "RTK", etc.
    float mHdop;
    float mPdop;
    float mVdop;

    UiElementDescriptor mUiElementDescriptor;
};

#endif // GPSSTAT_H
