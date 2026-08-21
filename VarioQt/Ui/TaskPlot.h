#ifndef TASKPLOT_H
#define TASKPLOT_H

#include <QWidget>
#include <QTimer>

#include "BasicUiElement.h"
#include "Ui/Utils/UiElementDescriptor.h"

#include "NavigationWaypoint/Task.h"
#include "NavigationUtils/FaiAssistCompute.h"

class TaskPlot : public BasicUiElement
{
    Q_OBJECT
public:
    explicit TaskPlot(UiElementDescriptor uiDescriptor, QWidget *parent = nullptr);


    void setPTask(Task *value);
    void zoomIn();
    void zoomOut();
    void zoomToExtent();

    QString getUnit() const;
    void setUnit(const QString &value);
    void hide();

    void setShowTaskData(bool value);

signals:

public slots:
    void focus();
    void unfocus();
    void shortPress(int btn);

private slots:
    void invalidateTimerTick();

private:
    UiElementDescriptor mUiElementDescriptor;
    bool showTaskData = false;
    Task *pTask;
    FaiAssistCompute *pFac;
    QTimer invalidateTimer;
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;
    QString unit;

    static double _metersToPixels;

    bool _zoomExtentEnabled = true;
    bool gotFocus = false;
};

#endif // TASKPLOT_H
