#ifndef TASKWPGLIDEBOX_H
#define TASKWPGLIDEBOX_H

#include "../MagicBox.h"

#include <QTimer>

#include "Ui/Utils/UiElementDescriptor.h"

class TaskWpGlideBox : public MagicBox
{
public:
    explicit TaskWpGlideBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();

signals:

public slots:
};

#endif // GLIDEBOX_H
