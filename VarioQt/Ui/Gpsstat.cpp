#include "Gpsstat.h"

#include <QPainter>

#include "GpsStatView.h"
#include "Application/ApplicationManager.h"
#include "Avionics/FlightDataRouter.h"
#include "Nmea/NmeaParserManager.h"

namespace {
const int ExpiryTickMs = 250;
const int ReceiverSource = static_cast<int>(FlightIngress::Receiver);
}

GpsStat::GpsStat(UiElementDescriptor uiDescriptor, QWidget *parent)
    : BasicUiElement(parent)
{
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    /* Take the size we are given. The page is 300x400 upright and 400x300 on
       its side, and the layout is worked out from it rather than assumed. */
    resize(uiDescriptor.with, uiDescriptor.height);

    mElapsed.start();
    mClock = [this] { return mElapsed.elapsed(); };
    mExpiryTimer.setInterval(ExpiryTickMs);
    connect(&mExpiryTimer, &QTimer::timeout, this, &GpsStat::expireState);
    connect(&FlightDataRouter::instance(), &FlightDataRouter::sourceResetRequired,
            this, [this] { reset(); });
}

SatelliteState::Snapshot GpsStat::snapshot() const
{
    return mState.snapshot(ReceiverSource, mClock());
}

void GpsStat::showEvent(QShowEvent *event)
{
    BasicUiElement::showEvent(event);

    connect(&NmeaParserManager::instance().parser, &NmeaParser::gnssSentenceAccepted,
            this, &GpsStat::acceptSentence, Qt::UniqueConnection);
    mExpiryTimer.start();
}

void GpsStat::hideEvent(QHideEvent *event)
{
    BasicUiElement::hideEvent(event);

    disconnect(&NmeaParserManager::instance().parser, &NmeaParser::gnssSentenceAccepted,
               this, &GpsStat::acceptSentence);
    mExpiryTimer.stop();
    reset(); // nothing collected before a gap in reception may be shown again
}

void GpsStat::reset()
{
    mState.clear();
    update();
}

void GpsStat::acceptSentence(const FlightAcquisitionItem &item)
{
    if (item.token.generation != mGeneration) {
        mGeneration = item.token.generation;
        reset();
    }
    if (mState.ingest(static_cast<int>(item.channel), item.line.toLatin1(), mClock()))
        update();
}

// Runs whether or not sentences arrive, so a silent receiver empties the page.
void GpsStat::expireState()
{
    if (mState.expire(mClock()))
        update();
}

void GpsStat::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    GpsStatView::paint(painter, size(), pos(), ApplicationManager::instance().landscapeMode(),
                       snapshot());
}
