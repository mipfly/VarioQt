#ifndef THERMALMAP_H
#define THERMALMAP_H

#include <QObject>
#include <QList>
#include <QTimer>
#include <QElapsedTimer>

#include "NavigationUtils/Coord.h"

/* One 5-second aggregate of the flight path: the mean position over the
   interval and the mean vertical speed there. This is the compact unit the
   "Thermal FFT" band is built from (and the natural unit to later merge with
   thermal data shared by other gliders). */
struct ThermalCell
{
    Coord  coord;
    float  climb;   // mean vertical speed over the interval [m/s]
    qint64 tMs;     // acquisition time on the manager clock, for aging
};

/* Un-merged raw fix, kept only for a short window. Used by the centering band,
   which wind-advects each sample by its own age. */
struct RawSample
{
    Coord  coord;
    float  climb;   // vario at this fix [m/s]
    qint64 tMs;     // acquisition time on the manager clock
};

/* Rolling 15-minute memory of where the lift was, in ground coordinates (no
   wind drift). Populated continuously from the live GPS/vario feed, regardless
   of whether the band widget is on screen. */
class ThermalMap : public QObject
{
    Q_OBJECT
public:
    static ThermalMap &instance()
    {
        static ThermalMap instance;
        return instance;
    }

    void resetSourceState();
    bool available() const { return !mRaw.isEmpty() || !mCells.isEmpty(); }

    const QList<ThermalCell> &cells() const { return mCells; }

    // Raw, un-merged fixes over the last RawWindowMs (for the centering band).
    const QList<RawSample> &rawSamples() const { return mRaw; }

    // Current value of the manager clock, so callers can age raw samples.
    qint64 elapsedMs() const { return mClock.elapsed(); }

private slots:
    void onCoord(Coord coord);
    void flush();

private:
    explicit ThermalMap(QObject *parent = nullptr);

    static const int IntervalMs   = 5 * 1000;        // one cell per 5 s
    static const int WindowMs     = 15 * 60 * 1000;  // 15 min rolling window
    static const int RawWindowMs  = 45 * 1000;       // short raw window (centering)

    QTimer        mFlushTimer;
    QElapsedTimer mClock;

    // Accumulation for the current 5-second interval.
    double mSumLat = 0.0, mSumLon = 0.0, mSumClimb = 0.0;
    int    mCount = 0;

    QList<ThermalCell> mCells;
    QList<RawSample>   mRaw;
};

#endif // THERMALMAP_H
