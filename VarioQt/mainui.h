#ifndef MAINUI_H
#define MAINUI_H

#include <QTextStream>
#include <QWidget>

#include "MenuDialog.h"
#include "Menu/EndFlightMenu.h"
#include "Ui/DynamicUi.h"
#include "Ui/SettingsHoldController.h"
#include "RotatableWidget.h"
#include "Demo/DemoUiHost.h"
#include <memory>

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
#ifdef VARIOQT_DESKTOP_IGC
    DynamicUi &desktopReplayPages() { return mDynamicUi; }
#endif
    MenuDialog &endFlightDialog() { return mEndFlightDialog; }
    SettingsHoldController &settingsHoldController() { return mSettingsHold; }

public slots:
    void gpioPressed(int btn);
    void gpioLongPressed(int btn);
    void gpioDown(int btn);
    void gpioReleased(int btn);
    void startDemo();

    void displayMessage(QString caption, QString message);
    void updateAvailableProcess();
    void updateSuccessfullProcess();
    void osUpdateAvailableProcess(const QString &from, const QString &to);
    void showNavMenu(BasicUiElement* taskPlot);
    void showFAIMenu(BasicUiElement* trianglePlot);
    void showAirspaceMenu();
    void displayInfo(QString file);
private:
    MenuDialog menuDialog;
    MenuDialog mEndFlightDialog;
    EndFlightMenu mEndFlightMenu;
    SettingsHoldController mSettingsHold;
    Ui::mainui *ui;
    DynamicUi mDynamicUi;
    DemoUiHost *mDemo = nullptr; // null on targets without DEMO (OneX)
    void placeDemoIndicator();

protected:
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter( QObject *o, QEvent *e )Q_DECL_OVERRIDE;
};

#endif // MAINUI_H
