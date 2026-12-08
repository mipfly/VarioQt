#ifndef GPSSTAT_H
#define GPSSTAT_H

#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>
#include <functional>
#include "BasicUiElement.h"
#include "Utils/UiElementDescriptor.h"
#include "Avionics/FlightAcquisition.h"
#include "Nmea/SatelliteState.h"

// GPS STATUS page: feeds the internal receiver's accepted sentences into
// SatelliteState and draws its current snapshot.
class GpsStat : public BasicUiElement
{
    Q_OBJECT
public:
    explicit GpsStat(UiElementDescriptor uiDescriptor, QWidget *parent = nullptr);

    // Monotonic milliseconds; replaceable so expiry can be tested.
    void setClock(std::function<qint64()> clock) { mClock = clock; }
    SatelliteState::Snapshot snapshot() const;

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private slots:
    void acceptSentence(const FlightAcquisitionItem &item);
    void expireState();

private:
    void reset();

    SatelliteState mState;
    QElapsedTimer mElapsed;
    QTimer mExpiryTimer;
    std::function<qint64()> mClock;
    quint64 mGeneration = 0;
    UiElementDescriptor mUiElementDescriptor;
};

#endif // GPSSTAT_H
