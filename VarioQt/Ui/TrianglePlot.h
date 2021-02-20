#ifndef TRIANGLEPLOT_H
#define TRIANGLEPLOT_H

#include <QTimer>
#include "NavigationWaypoint/Task.h"
#include "NavigationUtils/FaiAssistCompute.h"
#include "LK8000OLC/olc.h"
#include "BasicUiElement.h"
#include "Utils/UiElementDescriptor.h"

class TrianglePlot : public BasicUiElement
{
    Q_OBJECT
public:
    explicit TrianglePlot(UiElementDescriptor uiDescriptor, QWidget *parent = nullptr);

    void zoomIn();
    void zoomOut();
    void zoomToExtent();
signals:

public slots:

private slots:
    void invalidateTimerTick();


private:
    UiElementDescriptor mUiElementDescriptor;
    Task *pTask;
    OLC *pOLC;
    FaiAssistCompute *pFac;
    QTimer invalidateTimer;
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;

    static double _metersToPixels;
};

#endif // TRIANGLEPLOT_H
