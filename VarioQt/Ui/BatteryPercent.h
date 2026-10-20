// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef BATTERYPERCENT_H
#define BATTERYPERCENT_H
#include "BasicUiElement.h"
#include "Utils/BatteryWidgetSupport.h"
class BatteryPercent final : public BasicUiElement
{
public:
    explicit BatteryPercent(QWidget *parent);
    void bindRuntime();
    void retire() { mSupport.retire(); }
    template<class Source>
    void attach(Source &source, void (Source::*signal)(), BatteryPresentationBinding::Accessor accessor)
    { mSupport.attach(source, signal, std::move(accessor)); }
protected:
    void paintEvent(QPaintEvent *) override;
private:
    BatteryWidgetSupport mSupport;
};
#endif
