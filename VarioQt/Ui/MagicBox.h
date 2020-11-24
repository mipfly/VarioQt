#ifndef MAGICBOX_H
#define MAGICBOX_H

#include <QWidget>

class MagicBox : public QWidget
{
    Q_OBJECT
public:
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
    bool mBorder;
    bool mHideUnit;
    QString mCaption;
    int mWidth;
    int mHeight;
    QString mUnit;
    QString mValue;

    int mValueHeight = 22;
    int mUnitHeight = 14;

    virtual void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;

signals:

public slots:
};

#endif // MAGICBOX_H
