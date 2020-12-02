#ifndef BASICUIELEMENT_H
#define BASICUIELEMENT_H

#include <QWidget>

class BasicUiElement : public QWidget
{
public:
    BasicUiElement(QWidget* parent);

protected:
    void setFunctionFocusable(bool focusable);
    bool mFunctionFocusable = false;
    bool mFunctionFocused = false;

    virtual bool setFocus();
    virtual bool looseFocus();
    bool hasFocus();
};

#endif // BASICUIELEMENT_H
