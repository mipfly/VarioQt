// SPDX-License-Identifier: GPL-3.0-or-later
#include "Ui/BatteryGraphic.h"
#include "Ui/BatteryPercent.h"
#include "Hardware/HardwareManager.h"
namespace {
template<class Widget> void attachRuntime(Widget &widget)
{
    auto &owner = HardwareManager::instance();
    const QPointer<HardwareManager> alive(&owner);
    widget.attach(owner, &HardwareManager::batterySnapshotChanged,
                  [alive] { return alive ? alive->batterySnapshot() : BatteryProvider::Snapshot{}; });
}
}
void BatteryGraphic::bindRuntime() { attachRuntime(*this); }
void BatteryPercent::bindRuntime() { attachRuntime(*this); }
