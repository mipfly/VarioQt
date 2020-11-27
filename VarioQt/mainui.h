#ifndef MAINUI_H
#define MAINUI_H

#include <QWidget>
#include "UnitsUtils/Speed.h"
#include "Ui/MagicBox.h"

namespace Ui {
class mainui;
}

class mainui : public QWidget
{
    Q_OBJECT

public:
    explicit mainui(QWidget *parent = 0);
    ~mainui();

private:
    Ui::mainui *ui;


    MagicBox *mb;

public slots:
    void speedReceive(Speed sp);

protected:
    void keyPressEvent(QKeyEvent *event) Q_DECL_OVERRIDE;
};

#endif // MAINUI_H
