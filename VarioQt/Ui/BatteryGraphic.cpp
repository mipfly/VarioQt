// SPDX-License-Identifier: GPL-3.0-or-later
#include "BatteryGraphic.h"
#include "Utils/BatteryRasterRenderer.h"
#include "Utils/StatusIndicatorColours.h"
#include <QPainter>
BatteryGraphic::BatteryGraphic(QWidget *parent) : BasicUiElement(parent), mSupport(*this)
{
    setFixedSize(28, 12);
    mSupport.ready();
}
void BatteryGraphic::paintEvent(QPaintEvent *)
{
    if (!mSupport.ready()) return;
    const QPointer<QWidget> alive(this);
    const auto value = mSupport.value();
    if (!alive || !mSupport.ready()) return;
    QImage image = BatteryRasterRenderer::graphic(value);
    // M7D.3: critical level (valid, <= 10 %) draws the raster ink red on RBW.
    if (StatusIndicatorColours::alert(StatusIndicatorColours::batteryCritical(value.percentageValid, value.percentage)))
        image = StatusIndicatorColours::alertInk(image);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.setRenderHint(QPainter::TextAntialiasing, false);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter.drawImage(QPoint(0, 0), image);
}
