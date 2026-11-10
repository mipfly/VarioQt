#ifndef TRIANGLEPLOT_H
#define TRIANGLEPLOT_H

#include <QTimer>
#include "NavigationWaypoint/Task.h"
#include "NavigationUtils/FaiAssistCompute.h"
#include "LK8000OLC/olc.h"
#include "BasicUiElement.h"
#include "Demo/DemoFlightHistory.h"
#include "Utils/UiElementDescriptor.h"

class TrianglePlot : public BasicUiElement
{
    Q_OBJECT
public:
    explicit TrianglePlot(UiElementDescriptor uiDescriptor, QWidget *parent = nullptr, DemoFlightHistory *history = nullptr);

    void zoomIn();
    void zoomOut();
    void zoomToExtent();
signals:

public slots:
    void focus();
    void unfocus();
    void shortPress(int btn);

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
    QPointer<DemoFlightHistory> mDemoHistory;
    void paintDemo();
    bool gotFocus = false;
};

#endif // TRIANGLEPLOT_H
