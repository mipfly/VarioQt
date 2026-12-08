#ifndef MENUDIALOG_H
#define MENUDIALOG_H

#include <QDialog>
#include <QList>
#include <QPointer>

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
    // Embedded requires a parent viewport; default callers remain native dialogs.
    // Only one embedded menu may reserve a viewport, including during Qt
    // callbacks and ancestor suspension. Rejected siblings require a retry.
    enum class Presentation { Standalone, Embedded };
    explicit MenuDialog(QWidget *parent = nullptr, Presentation presentation = Presentation::Standalone);
    bool embeddedPresentation() const { return mPresentation == Presentation::Embedded; }
    void setVisible(bool visible) override;
    void presentEmbeddedDialog(QDialog *dialog);
    ~MenuDialog();

    void requestDemo() { emit demoRequested(); }
    void goBack();
    void resetToRoot();
    void setRootMenu(MenuListModel *model);
    void setCloseOnRootBack(bool close) { mCloseOnRootBack = close; }
    int currentRow() const;
    void checkDescAtLastIndex();
    void selectIndex(int index);
    /* For menus that update themselves: only the one on screen moves the cursor. */
    const MenuListModel *currentMenu() const { return crtMenu; }
    void goToNav(BasicUiElement* taskPlot);
    void goToFAI(BasicUiElement* trianglePlot);
    void goToAirspace();

    /* Re-read the menu font from settings and apply it, so a size change shows
       up straight away instead of at the next restart. */
    void applyMenuFont();

    void updateOrientation() override;
signals:
    void demoRequested();
public slots:

    void gpioPressed(int btn);
    void gpioLongPressed(int btn);
    void gpioRepeatedPressed(int btn);
    void rowChanged(const QModelIndex &current, const QModelIndex &previous);

    void choicePressed(const QModelIndex &index);

private:
    const Presentation mPresentation;
    // Every phase except Hidden reserves the viewport. Transition phases own
    // Qt calls; Suspended retains intent with an explicitly hidden child.
    enum class VisibilityPhase { Hidden, Suspended, Showing, Visible, Hiding, ReplacingChild, Destroying };
    VisibilityPhase mVisibilityPhase = VisibilityPhase::Hidden;
    bool mWantsVisible = false;
    bool mRegistered = false; // Actual ApplicationManager entry/GPIO connections only.
    bool mCloseOnRootBack = false;
    QPointer<QDialog> mEmbeddedDialog;
    // Serialize child close/show callbacks. Null is a dismissal request;
    // newer requests supersede older ones, which are explicitly retired.
    QList<QPointer<QDialog>> mEmbeddedRequests;
    Ui::MenuDialog *ui;
    MainMenu rootMenu;
    MenuListModel *crtMenu;

    QMetaObject::Connection rowChangeConn;
    QMetaObject::Connection dlgRowChangeConn;

    void setupUI();
    void checkDescAtIndex(int index);
    bool canActivateEmbedded() const;
    bool visibilityTransitionInProgress() const;
    void reconcileVisibility();
    void unregisterMenu();
    bool canPresentEmbeddedDialog() const;
    void reconcileEmbeddedDialogs();
    void dismissEmbeddedDialogs();
    void retireEmbeddedDialog(QPointer<QDialog> dialog);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    bool event(QEvent *event) override;
    void showEvent( QShowEvent * event )Q_DECL_OVERRIDE;
    void hideEvent( QHideEvent * event )Q_DECL_OVERRIDE;
};

#endif // MENUDIALOG_H
