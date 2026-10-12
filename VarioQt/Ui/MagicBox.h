#ifndef MAGICBOX_H
#define MAGICBOX_H

#include <QWidget>

#include "Ui/Utils/UiElementDescriptor.h"
#include "Ui/BasicUiElement.h"

class MagicBox : public BasicUiElement
{
    Q_OBJECT
public:
    explicit MagicBox(UiElementDescriptor uiDescriptor, QWidget *parent = nullptr);
    explicit MagicBox(QWidget *parent = nullptr);

    bool border() const;
    void setBorder(bool border);

    QString caption() const;
    void setCaption(const QString &caption);

    int width() const;
    void setWidth(int width);

    int height() const;
    void setHeight(int height);

    void setUnit(const QString &unit);

    void setValue(const QString &value);

    void setHideUnit(bool hideUnit);

    void setValueHeight(int valueHeight);

    void setUnitHeight(int unitHeight);

protected:
    void watchFlightSourceInvalidation();
    UiElementDescriptor mUiElementDescriptor;
    QString mValue;

    virtual void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;

signals:

public slots:
};

#endif // MAGICBOX_H
