#ifndef FANETPLUSMANAGER_H
#define FANETPLUSMANAGER_H

#include <QObject>
#include <QHash>
#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Height.h"
#include "UnitsUtils/Speed.h"

class FanetPlusCraft
{
public:
    /* Which receiver reported the aircraft. */
    enum Source { SourceFanet, SourceFlarm, SourceAdsl };

    /* Address types, numbered as ADS-L numbers them so that a FANET or FLARM
       address seen by the FANET+ module and the same address relayed over
       ADS-L compare equal. */
    enum AddressType
    {
        AddrRandom = 0,     // ADS-L privacy address; changes every boot
        AddrIcao = 5,
        AddrFlarm = 6,
        AddrOgn = 7,
        AddrFanet = 8
    };

    explicit FanetPlusCraft();
    QString flarmId() const;
    void setFlarmId(const QString &flarmId);

    QString name() const;
    void setName(const QString &name);

    Coord coord() const;
    void setCoord(const Coord &coord);

    Speed speed() const;
    void setSpeed(const Speed &speed);

    Speed verticalSpeed() const;
    void setVerticalSpeed(const Speed &verticalSpeed);

    Angle course() const;
    void setCourse(const Angle &course);

    Height gpsHeight() const;
    void setGpsHeight(const Height &gpsHeight);

    Height mslHeight() const;
    void setMslHeight(const Height &mslHeight);

    QTime lastInfo() const;
    void setLastInfo(const QTime &lastInfo);

    Source source() const { return mSource; }
    void setSource(Source source) { mSource = source; }

    /* Identity used to merge reports of one aircraft from different
       receivers: the address type plus the 24-bit address. */
    int addressType() const { return mAddressType; }
    quint32 address() const { return mAddress; }
    void setAddress(int addressType, quint32 address);

    /* ADS-L aircraft category (spec G.1.3), -1 when unknown. */
    int adslCategory() const { return mAdslCategory; }
    void setAdslCategory(int category) { mAdslCategory = category; }

    /* FANET aircraft type (0 other, 1 paraglider, ... 7 UAV), -1 unknown. */
    int fanetType() const { return mFanetType; }
    void setFanetType(int type) { mFanetType = type; }

    /* FANET ground-tracking state, -1 when airborne. 12-15 are calls for
       help (technical, medical, distress). */
    int groundState() const { return mGroundState; }
    void setGroundState(int state) { mGroundState = state; }
    bool needsHelp() const { return mGroundState >= 12 && mGroundState <= 15; }

    /* Signal of the last packet, as the vario board's SX1262 reported it:
       RSSI in dBm, SNR in dB (FANET only). NoSignal when not reported. */
    static constexpr int NoSignal = -1000;
    int rssi() const { return mRssi; }
    void setRssi(int rssi) { mRssi = rssi; }
    int snr() const { return mSnr; }
    void setSnr(int snr) { mSnr = snr; }

    /* Range-test bookkeeping, kept by FanetPlusManager across reports of
       one aircraft: packets heard since it appeared, and the farthest
       distance (m) at which one was heard, -1 while our own position is
       unknown. */
    int packets() const { return mPackets; }
    double maxDistance() const { return mMaxDistance; }
    void setStats(int packets, double maxDistance)
    { mPackets = packets; mMaxDistance = maxDistance; }

private:
    Coord mCoord;
    Speed mSpeed;
    Speed mVerticalSpeed;
    Angle mCourse;
    Height mGpsHeight;
    Height mMslHeight;
    QTime mLastInfo;
    QString mFlarmId = "";
    QString mName = "";
    Source mSource = SourceFanet;
    int mAddressType = -1;
    quint32 mAddress = 0;
    int mAdslCategory = -1;
    int mFanetType = -1;
    int mGroundState = -1;
    int mRssi = NoSignal;
    int mSnr = NoSignal;
    int mPackets = 0;
    double mMaxDistance = -1;
};

class FanetPlusManager : public QObject
{
    Q_OBJECT
public:
    static FanetPlusManager & instance()
    {
        static FanetPlusManager instance;
        return instance;
    }
    QList<FanetPlusCraft> trackedCrafts() const;
    void processCraft(const FanetPlusCraft &craft);

    /* FANET pilot names arrive in their own message every few minutes, so
       they are kept by address and attached to every report of that
       aircraft, whichever receiver heard it. */
    void processName(int addressType, quint32 address, const QString &name);

private:
    explicit FanetPlusManager(QObject *parent = nullptr);
    virtual ~FanetPlusManager(){}
    int searchAircraft(const FanetPlusCraft &craft) const;
    void dropStale();
    QList<FanetPlusCraft> mTrackedCrafts;
    QHash<quint64, QString> mNames;
    static quint64 nameKey(int addressType, quint32 address)
    { return (quint64(quint32(addressType)) << 32) | address; }
};

#endif // FANETPLUSMANAGER_H
