#ifndef BASICSPEEDBOX_H
#define BASICSPEEDBOX_H

#include "../MagicBox.h"

#include "Ui/Utils/UiElementDescriptor.h"
#include "UnitsUtils/Speed.h"
class LiveXcSession;

class BasicSpeedBox : public MagicBox
{
public:
    BasicSpeedBox(UiElementDescriptor uiDescriptor,QWidget *parent = nullptr);
    // Read-only binding to an application-owned session. Call once on the UI
    // thread; never initializes acquisition, schedules jobs or owns the session.
    void bindLiveXcSession(LiveXcSession *session);
protected:
    void setSpeed(Speed speed);
};

#endif // BASICSPEEDBOX_H
