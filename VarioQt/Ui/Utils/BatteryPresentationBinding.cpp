// SPDX-License-Identifier: GPL-3.0-or-later
#include "BatteryPresentationBinding.h"

BatteryPresentationBinding::BatteryPresentationBinding(QObject &receiver, QObject &source,
        Accessor accessor, std::function<void()> repaint)
    : QObject(&receiver), mReceiver(&receiver), mSource(&source), mAccessor(std::move(accessor)),
      mRepaint(std::move(repaint))
{}

BatteryPresentationBinding::Value BatteryPresentationBinding::value() const
{
    if (QThread::currentThread() != thread() || !mReceiver || !mSource || !mAccessor
            || mSource->thread() != thread()) return Value();
    const QPointer<BatteryPresentationBinding> alive(const_cast<BatteryPresentationBinding *>(this));
    const QPointer<QObject> source(mSource);
    const auto accessor = mAccessor; // survives reentrant destruction of closure storage
    const auto revision = mRevision;
    const auto snapshot = accessor();
    // Even an injected accessor which enters a nested loop cannot restore an
    // earlier result after a notification, detach or source/receiver retirement.
    if (!alive || !source || !alive->mReceiver || !alive->mSource
            || revision != alive->mRevision) return Value();
    Value result;
    result.percentageValid = snapshot.percentageValid;
    if (result.percentageValid) result.percentage = snapshot.percentage;
    return result;
}

void BatteryPresentationBinding::refresh()
{
    if (!mReceiver) return; // parent's destroyed fan-out precedes child deletion
    const QPointer<BatteryPresentationBinding> alive(this);
    const auto revision = ++mRevision;
    const auto current = value();
    if (!alive || !mReceiver || revision != mRevision || current == mLastDisplay) return;
    mLastDisplay = current;
    const auto repaint = mRepaint;
    if (repaint) repaint(); // may delete receiver/binding; no access afterward
}

void BatteryPresentationBinding::detach()
{
    if (QThread::currentThread() != thread()) return;
    QObject::disconnect(mChangeConnection);
    QObject::disconnect(mDestroyedConnection);
    mSource.clear();
    mAccessor = Accessor();
    refresh();
}
