#include "DemoIndicator.h"
#include <QFontMetrics>
DemoIndicator::DemoIndicator(QWidget *parent) : QLabel(parent) {
    QFont face(QStringLiteral("Pixel Operator")); face.setPixelSize(16);
    face.setStyleStrategy(QFont::NoAntialias); setFont(face);
    setStyleSheet(QStringLiteral("QLabel { color: black; background: white; }"));
    setAttribute(Qt::WA_TransparentForMouseEvents); hide();
}
void DemoIndicator::setCounter(const QString &value) {
    if (text() != value) setText(value);
    setVisible(!value.isEmpty()); place();
}
void DemoIndicator::place() {
    if (!parentWidget() || !isVisible()) return;
    QFont face = font(); face.setPixelSize(16);
    while (face.pixelSize() > 10 && QFontMetrics(face).horizontalAdvance(text())+6 > parentWidget()->width())
        face.setPixelSize(face.pixelSize()-2);
    if (font() != face) setFont(face);
    const int bar = qMin(parentWidget()->width(),QFontMetrics(face).horizontalAdvance(text())+6);
    // Small top caption band, rather than the full-screen numerical value area.
    setGeometry(qMax(0,(parentWidget()->width()-bar)/2),0,bar,18); raise();
}
