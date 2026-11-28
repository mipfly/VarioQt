#ifndef NUMERICTRIGGER_H
#define NUMERICTRIGGER_H

#include <QString>
#include <QtGlobal>
#include <cmath>
#include "Ui/Utils/UiElementDescriptor.h"

/* M7D simple numeric conditional colours (valueBelow / valueAbove).

   A numeric Box passes its typed value, in its display unit and before string
   formatting, to MagicBox::setNumericState(). While the trigger is active the
   Box's trigger* colour roles replace its static roles, and the M7D.1
   resolver (BoxColourScheme) then applies the usual display adaptation.

   State rules (State::update):
   - Activation is immediate when a valid, finite value is strictly beyond the
     threshold (valueBelow: value < threshold; valueAbove: value > threshold).
     Equality never activates.
   - Release hysteresis: once active, the trigger stays active until the
     condition has been false (equality included) on every update for at least
     ReleaseHoldMs. A value beyond the threshold again cancels the release.
   - An invalid or non-finite value releases the trigger immediately, without
     the hold, and clears any pending release. */
namespace NumericTrigger {

using Kind = UiElementDescriptor::NumericTrigger;

inline Kind parseKind(const QString &name)
{
    if (name == QLatin1String("valueBelow")) return Kind::ValueBelow;
    if (name == QLatin1String("valueAbove")) return Kind::ValueAbove;
    return Kind::None;
}

// Finite decimal number (C locale, as QString::toDouble); false otherwise.
inline bool parseThreshold(const QString &text, double &threshold)
{
    bool ok = false;
    const double v = text.trimmed().toDouble(&ok);
    if (!ok || !std::isfinite(v)) return false;
    threshold = v;
    return true;
}

inline bool condition(Kind kind, double threshold, double value)
{
    if (kind == Kind::ValueBelow) return value < threshold;
    if (kind == Kind::ValueAbove) return value > threshold;
    return false;
}

struct State {
    static const qint64 ReleaseHoldMs = 1000;
    bool active = false;
    bool releasing = false;
    qint64 releaseSince = 0;

    bool update(Kind kind, double threshold, double value, bool valid, qint64 nowMs)
    {
        if (kind == Kind::None || !valid || !std::isfinite(value)) {
            active = releasing = false;
            return active;
        }
        if (condition(kind, threshold, value)) {
            active = true;
            releasing = false;
        } else if (active) {
            if (!releasing) {
                releasing = true;
                releaseSince = nowMs;
            } else if (nowMs - releaseSince >= ReleaseHoldMs) {
                active = releasing = false;
            }
        }
        return active;
    }
};

// The descriptor whose colour roles apply while the trigger is active.
inline UiElementDescriptor activeRoles(const UiElementDescriptor &d)
{
    UiElementDescriptor r = d;
    using C = UiElementDescriptor::BoxColour;
    if (d.triggerCaptionFg != C::Unset) r.captionFg = d.triggerCaptionFg;
    if (d.triggerCaptionBg != C::Unset) r.captionBg = d.triggerCaptionBg;
    if (d.triggerValueFg != C::Unset) r.valueFg = d.triggerValueFg;
    if (d.triggerValueBg != C::Unset) r.valueBg = d.triggerValueBg;
    return r;
}

} // namespace NumericTrigger

#endif // NUMERICTRIGGER_H
