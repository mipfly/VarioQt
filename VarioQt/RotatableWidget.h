#ifndef ROTATABLEWIDGET_H
#define ROTATABLEWIDGET_H

class RotatableWidget
{
public:
    explicit RotatableWidget();
    virtual ~RotatableWidget() = default; // Add virtual destructor
    virtual void updateOrientation() = 0;
};

#endif // ROTATABLEWIDGET_H
