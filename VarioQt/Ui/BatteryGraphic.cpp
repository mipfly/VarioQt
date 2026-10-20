// SPDX-License-Identifier: GPL-3.0-or-later
#include "BatteryGraphic.h"
#include "Utils/BatteryRasterRenderer.h"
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
    const QImage image = BatteryRasterRenderer::graphic(value);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.setRenderHint(QPainter::TextAntialiasing, false);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter.drawImage(QPoint(0, 0), image);
}
