#ifndef GLIDEBOX_H
#define GLIDEBOX_H

#include "../MagicBox.h"

#include <QTimer>

#include "Ui/Utils/UiElementDescriptor.h"

class GlideBox : public MagicBox
{
public:
    explicit GlideBox(UiElementDescriptor uiDescriptor, QWidget *parent);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();

signals:

public slots:
};

#endif // GLIDEBOX_H
