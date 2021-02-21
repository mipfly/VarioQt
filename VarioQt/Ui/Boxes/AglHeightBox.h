#ifndef AGLHEIGHTBOX_H
#define AGLHEIGHTBOX_H

#include <QTimer>

#include "BasicHeightBox.h"

class AglHeightBox : public BasicHeightBox
{
public:
    AglHeightBox(UiElementDescriptor uiDescriptor, QWidget *parent = nullptr);

private:
    QTimer mRefreshTimer;

private slots:
    void refreshTimerTick();
};
#endif // AGLHEIGHTBOX_H
