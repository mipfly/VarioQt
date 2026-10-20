// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef BATTERY_PRESENTATION_BINDING_H
#define BATTERY_PRESENTATION_BINDING_H
#include <QObject>
#include <QPointer>
#include <QThread>
#include <functional>
#include <stdexcept>
#include "Hardware/BatteryProvider.h"

// Read-only application-thread bridge. Own one child binding per future widget.
// No provider, qualification, timer, legacy power getter or rendering dependency.
class BatteryPresentationBinding final : public QObject
{
public:
    struct Value {
        bool percentageValid = false;
        int percentage = 0;
        bool operator==(const Value &other) const {
            return percentageValid == other.percentageValid
                    && (!percentageValid || percentage == other.percentage);
        }
        bool operator!=(const Value &other) const { return !(*this == other); }
    };
    using Accessor = std::function<BatteryProvider::Snapshot()>;
    // signal must be the source owner's parameterless batterySnapshotChanged.
    // accessor must synchronously read that same owner's effective snapshot.
    // repaint is only an invalidation hint; paint must call value() afresh.
    template<class Source>
    static BatteryPresentationBinding *attach(QObject &receiver, Source &source,
            void (Source::*signal)(), Accessor accessor, std::function<void()> repaint)
    {
        if (receiver.thread() != QThread::currentThread()
                || source.thread() != receiver.thread() || !accessor)
            throw std::logic_error("battery binding requires one owner thread and accessor");
        auto binding = new BatteryPresentationBinding(receiver, source, std::move(accessor),
                                                       std::move(repaint));
        const QPointer<BatteryPresentationBinding> alive(binding);
        binding->mChangeConnection = QObject::connect(&source, signal, binding,
                                                       [binding] { binding->refresh(); });
        binding->mDestroyedConnection = QObject::connect(&source, &QObject::destroyed,
                                                         binding, [binding] { binding->detach(); });
        binding->refresh(); // attachment may synchronously retire the receiver
        return alive.data();
    }
    Value value() const; // detached CURRENT value, including during paint
    void detach(); // retires accessor and already queued notification effects
private:
    BatteryPresentationBinding(QObject &receiver, QObject &source, Accessor accessor,
                               std::function<void()> repaint);
    void refresh();
    QPointer<QObject> mReceiver, mSource;
    Accessor mAccessor;
    std::function<void()> mRepaint;
    QMetaObject::Connection mChangeConnection, mDestroyedConnection;
    quint64 mRevision = 0;
    Value mLastDisplay; // equality comparison only; value() never returns this
};
#endif
