#ifndef MAINUI_H
#define MAINUI_H

#include <QWidget>
#include "MenuDialog.h"

namespace Ui {
class mainui;
}

class mainui : public QWidget
{
    Q_OBJECT

public:
    explicit mainui(QWidget *parent = 0);
    ~mainui();

public slots:
    void gpioPressed(int btn);
    void gpioLongPressed(int btn);

private:
    MenuDialog menuDialog;
    Ui::mainui *ui;
    QList<QWidget*> mWidgetList;

protected:
        bool eventFilter( QObject *o, QEvent *e )Q_DECL_OVERRIDE;
};

#endif // MAINUI_H
