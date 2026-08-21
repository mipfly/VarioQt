#ifndef MAINUI_H
#define MAINUI_H

#include <QTextStream>
#include <QWidget>

#include "MenuDialog.h"
#include "Ui/DynamicUi.h"
#include "RotatableWidget.h"

namespace Ui {
class mainui;
}

class mainui : public QWidget, public RotatableWidget
{
    Q_OBJECT

public:
    explicit mainui(QWidget *parent = 0);
    void updateOrientation() override;

    /* Opens the satellite view, which lives outside the layout pages. */
    void showGpsStatusPage();

    ~mainui();

public slots:
    void gpioPressed(int btn);
    void gpioLongPressed(int btn);
    void gpioDown(int btn);

    void displayMessage(QString caption, QString message);
    void updateAvailableProcess();
    void updateSuccessfullProcess();
    void showNavMenu(BasicUiElement* taskPlot);
    void showFAIMenu(BasicUiElement* trianglePlot);
    void showAirspaceMenu();
    void displayInfo(QString file);
private:
    MenuDialog menuDialog;
    Ui::mainui *ui;
    DynamicUi mDynamicUi;

protected:
    bool eventFilter( QObject *o, QEvent *e )Q_DECL_OVERRIDE;
};

#endif // MAINUI_H
