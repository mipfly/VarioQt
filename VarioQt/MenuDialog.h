#ifndef MENUDIALOG_H
#define MENUDIALOG_H

#include <QDialog>

#include "MenuListModel.h"
#include "Menu/MainMenu.h"

#include "Ui/BasicUiElement.h"
#include "RotatableWidget.h"

namespace Ui {
class MenuDialog;
}

class MenuDialog : public QDialog, public RotatableWidget
{
    Q_OBJECT

public:
    explicit MenuDialog(QWidget *parent = 0);
    ~MenuDialog();

    void goBack();
    void resetToRoot();
    void checkDescAtLastIndex();
    void selectIndex(int index);
    void goToNav(BasicUiElement* taskPlot);
    void goToFAI(BasicUiElement* trianglePlot);
    void goToAirspace();

    /* Re-read the menu font from settings and apply it, so a size change shows
       up straight away instead of at the next restart. */
    void applyMenuFont();

    void updateOrientation() override;
public slots:

    void gpioPressed(int btn);
    void gpioLongPressed(int btn);
    void gpioRepeatedPressed(int btn);
    void rowChanged(const QModelIndex &current, const QModelIndex &previous);

    void choicePressed(const QModelIndex &index);

private:
    Ui::MenuDialog *ui;
    MainMenu rootMenu;
    MenuListModel *crtMenu;

    QMetaObject::Connection rowChangeConn;
    QMetaObject::Connection dlgRowChangeConn;

    void setupUI();
    void checkDescAtIndex(int index);

protected:
    void showEvent( QShowEvent * event )Q_DECL_OVERRIDE;
    void hideEvent( QHideEvent * event )Q_DECL_OVERRIDE;
};

#endif // MENUDIALOG_H
