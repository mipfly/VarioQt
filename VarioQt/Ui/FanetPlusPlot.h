#ifndef FANETPLUSPLOT_H
#define FANETPLUSPLOT_H

#include <QTimer>

#include "Ui/BasicUiElement.h"
#include "Ui/Utils/UiElementDescriptor.h"
#include "NavigationUtils/Coord.h"
#include "UnitsUtils/Height.h"
#include "UnitsUtils/Degree.h"
#include "UnitsUtils/Speed.h"

class FanetPlusPlot : public BasicUiElement
{
public:
    FanetPlusPlot(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    UiElementDescriptor mUiElementDescriptor;
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;
    void drawCraft(QPainter &painter, QPoint cartezian, Angle heading, Height height, Speed vSpeed, QColor fillColor, const QString &label = QString());

    QTimer mUpdateTimer;
    static float _metersToPixels;

private slots:
    void updateTimerTick();
};

#endif // FANETPLUSPLOT_H
