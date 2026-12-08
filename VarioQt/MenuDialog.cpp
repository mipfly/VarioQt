#include "MenuDialog.h"
#include "ui_MenuDialog.h"

#include "GlobalDefines.h"

#include <QFont>
#include <QDebug>
#include <QEvent>
#include <QChildEvent>

#include "Application/ApplicationManager.h"
#include "Hardware/HardwareManager.h"

#include "Menu/Task/TaskNavigationMenu.h"
#include "Menu/Task/FaiNavigationMenu.h"
#include "Menu/Map/AirspaceViolationMenu.h"

MenuDialog::MenuDialog(QWidget *parent, Presentation presentation) :
    QDialog(parent),
    mPresentation(presentation),
    ui(new Ui::MenuDialog),
    rootMenu(*this ,nullptr, this),
    crtMenu(&rootMenu)
{
    ui->setupUi(this);
    if (embeddedPresentation()) {
        Q_ASSERT(parent);
        setWindowFlags(Qt::Widget);
        setWindowModality(Qt::NonModal);
        // A child otherwise becomes visible with its first ancestor show.
        // Settings must remain closed until an explicit navigation action.
        hide();
        setAttribute(Qt::WA_NoMousePropagation);
        setAttribute(Qt::WA_AcceptTouchEvents);
        setAutoFillBackground(true);
        QPalette background = palette(); background.setColor(QPalette::Window, Qt::white);
        setPalette(background);
        // LIVE elements remain direct children of mainui. Watch their creation
        // and subsequent shows/raises so reconstruction cannot overtake this
        // screen or its Analytics subtree. Native dialogs retain their layering.
        parent->installEventFilter(this);
        for (QObject *sibling : parent->children())
            if (sibling != this) sibling->installEventFilter(this);
    }
    setupUI();
    ui->listView->setModel(crtMenu);

    this->ui->listView->setCurrentIndex(crtMenu->index(0, 0));

    rowChangeConn = connect(ui->listView->selectionModel(), &QItemSelectionModel::currentRowChanged, crtMenu, &MenuListModel::rowChanged);
    dlgRowChangeConn = connect(ui->listView->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &MenuDialog::rowChanged);

    connect(this->ui->listView, SIGNAL(activated(QModelIndex)),
            this, SLOT(choicePressed(QModelIndex)));
}

MenuDialog::~MenuDialog()
{
    if (embeddedPresentation()) {
        // Terminal before closing Analytics: finished subscribers cannot reopen.
        mVisibilityPhase = VisibilityPhase::Destroying;
        mWantsVisible = false;
        QDialog::setVisible(false);
        dismissEmbeddedDialogs();
        reconcileEmbeddedDialogs();
        unregisterMenu();
    } else hide();
    delete ui;
}

bool MenuDialog::canActivateEmbedded() const
{
    if (!embeddedPresentation()) return true;
    // Reservation outlives registration through hide callbacks and suspension.
    const auto siblings = parentWidget()->findChildren<MenuDialog *>(QString(), Qt::FindDirectChildrenOnly);
    for (MenuDialog *sibling : siblings)
        if (sibling != this && sibling->embeddedPresentation()
            && sibling->mVisibilityPhase != VisibilityPhase::Hidden)
            return false;
    return true;
}

void MenuDialog::setVisible(bool visible)
{
    if (!embeddedPresentation()) { QDialog::setVisible(visible); return; }
    if (mVisibilityPhase == VisibilityPhase::Destroying) return;
    if (visible && !canActivateEmbedded()) {
        qWarning() << "Embedded MenuDialog activation rejected: viewport already has an active menu";
        return;
    }
    mWantsVisible = visible;
    if (!visible) dismissEmbeddedDialogs();
    if (visibilityTransitionInProgress())
        return; // The enclosing Qt call owns completion; last nested intent wins.
    reconcileVisibility();
}

bool MenuDialog::visibilityTransitionInProgress() const
{
    return mVisibilityPhase == VisibilityPhase::Showing || mVisibilityPhase == VisibilityPhase::Hiding
        || mVisibilityPhase == VisibilityPhase::ReplacingChild || mVisibilityPhase == VisibilityPhase::Destroying;
}

void MenuDialog::reconcileVisibility()
{
    // Own explicit operations and completion of ancestor-hide entry. Hold the
    // phase across full Qt calls, including children, callbacks and focus work.
    for (;;) {
        const bool visible = mWantsVisible && parentWidget()->isVisible();
        mVisibilityPhase = visible ? VisibilityPhase::Showing : VisibilityPhase::Hiding;
        QDialog::setVisible(visible);
        if (!visible) {
            unregisterMenu(); // Also balance a no-op hide.
            dismissEmbeddedDialogs();
        }
        // Child Qt operations share this transition authority. Owner visibility
        // requests during replacement are intents, never recursive Qt calls.
        mVisibilityPhase = VisibilityPhase::ReplacingChild;
        reconcileEmbeddedDialogs();
        if (mWantsVisible && parentWidget()->isVisible()) {
            if (!isVisible() || !mRegistered) continue;
            mVisibilityPhase = VisibilityPhase::Visible;
        } else {
            if (isVisible() || mRegistered) continue;
            mVisibilityPhase = mWantsVisible ? VisibilityPhase::Suspended : VisibilityPhase::Hidden;
        }
        return;
    }
}

void MenuDialog::unregisterMenu()
{
    if (!mRegistered) return;
    mRegistered = false;
    disconnect(&HardwareManager::instance(),&HardwareManager::gpioPressed,this,&MenuDialog::gpioPressed);
    disconnect(&HardwareManager::instance(),&HardwareManager::gpioLongPressed,this,&MenuDialog::gpioLongPressed);
    disconnect(&HardwareManager::instance(),&HardwareManager::gpioRepeatedPressed,this,&MenuDialog::gpioRepeatedPressed);
    ApplicationManager::instance().deleteWidget(this);
}

void MenuDialog::presentEmbeddedDialog(QDialog *dialog)
{
    Q_ASSERT(embeddedPresentation() && dialog && dialog->parentWidget() == this && !dialog->isWindow());
    if (dialog == mEmbeddedDialog && canPresentEmbeddedDialog()) return;
    mEmbeddedRequests.removeAll(QPointer<QDialog>(dialog));
    mEmbeddedRequests.append(QPointer<QDialog>(dialog));
    // A closing, suspended or unopened menu cannot accept a child activation.
    // Still retire the supplied child so it cannot show on ancestor restoration.
    if (!canPresentEmbeddedDialog()) mEmbeddedRequests.append(QPointer<QDialog>());
    if (!visibilityTransitionInProgress()) reconcileVisibility();
}

bool MenuDialog::canPresentEmbeddedDialog() const
{
    return mVisibilityPhase != VisibilityPhase::Hiding && mVisibilityPhase != VisibilityPhase::Destroying
        && mWantsVisible && mRegistered && isVisible() && parentWidget()->isVisible();
}

void MenuDialog::retireEmbeddedDialog(QPointer<QDialog> dialog)
{
    if (!dialog) return;
    dialog->close(); // Preserve finished signals and Analytics' normal retirement.
    if (dialog) dialog->hide(); // Explicitly hidden even if close was ignored.
    // A finished subscriber cannot revive the same retiring/deferred-delete child.
    if (dialog) mEmbeddedRequests.removeAll(dialog);
}

void MenuDialog::dismissEmbeddedDialogs()
{
    mEmbeddedRequests.append(QPointer<QDialog>());
}

void MenuDialog::reconcileEmbeddedDialogs()
{
    while (!mEmbeddedRequests.isEmpty()) {
        // Clear identity before emitting finished. Nested requests only enqueue;
        // none can recursively show a child or overwrite an outer assignment.
        const QPointer<QDialog> previous = mEmbeddedDialog;
        mEmbeddedDialog.clear();
        retireEmbeddedDialog(previous);
        while (mEmbeddedRequests.size() > 1) {
            const QPointer<QDialog> discarded = mEmbeddedRequests.takeFirst();
            retireEmbeddedDialog(discarded);
        }
        if (mEmbeddedRequests.isEmpty()) break;
        const QPointer<QDialog> next = mEmbeddedRequests.takeFirst();
        if (!next) continue;
        if (!canPresentEmbeddedDialog()) { retireEmbeddedDialog(next); continue; }
        mEmbeddedDialog = next;
        connect(next.data(), &QDialog::finished, this, [this, next]() {
            if (mEmbeddedDialog == next) mEmbeddedDialog.clear();
            if (canPresentEmbeddedDialog() && ApplicationManager::instance().isActiveWidget(this))
                ui->listView->setFocus(Qt::OtherFocusReason);
        });
        next->show();
        if (next && mEmbeddedDialog == next && mEmbeddedRequests.isEmpty()
            && canPresentEmbeddedDialog() && ApplicationManager::instance().isActiveWidget(next.data())) {
            next->raise();
            if (next && mEmbeddedDialog == next && mEmbeddedRequests.isEmpty()
                && canPresentEmbeddedDialog() && ApplicationManager::instance().isActiveWidget(next.data()))
                next->setFocus(Qt::OtherFocusReason);
        }
    }
}

bool MenuDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (embeddedPresentation()) {
        if (watched == parentWidget() && event->type() == QEvent::Show
            && mVisibilityPhase == VisibilityPhase::Suspended) {
            reconcileVisibility();
        } else if (watched == parentWidget() && event->type() == QEvent::ChildAdded) {
            QObject *child = static_cast<QChildEvent *>(event)->child();
            // ChildAdded can run before the derived widget is constructed.
            // Installing an QObject filter needs no widget cast at that point.
            if (child != this) child->installEventFilter(this);
        } else if (mRegistered && isVisible() && watched->isWidgetType()
                   && (event->type() == QEvent::Show || event->type() == QEvent::ZOrderChange)) {
            auto *sibling = static_cast<QWidget *>(watched);
            if (sibling != this && sibling->parentWidget() == parentWidget() && !sibling->isWindow())
                raise();
        }
    }
    return QDialog::eventFilter(watched, event);
}

bool MenuDialog::event(QEvent *event)
{
    if (embeddedPresentation()) {
        switch (event->type()) {
        case QEvent::MouseButtonPress: case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick: case QEvent::MouseMove: case QEvent::Wheel:
        case QEvent::TouchBegin: case QEvent::TouchUpdate: case QEvent::TouchEnd: case QEvent::TouchCancel:
            event->accept(); return true; // Stop unused viewport input at this screen boundary.
        default: break;
        }
    }
    return QDialog::event(event);
}

void MenuDialog::goBack()
{
    MenuListModel *old = crtMenu;
    crtMenu = crtMenu->parentMenu();
    crtMenu->before(*this);

    disconnect(rowChangeConn);
    disconnect(dlgRowChangeConn);

    ui->listView->setModel(crtMenu);
    ui->listView->setCurrentIndex(crtMenu->index(crtMenu->savedIndex()));
    checkDescAtIndex(crtMenu->savedIndex());

    rowChangeConn = connect(ui->listView->selectionModel(), &QItemSelectionModel::currentRowChanged, crtMenu, &MenuListModel::rowChanged);
    dlgRowChangeConn = connect(ui->listView->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &MenuDialog::rowChanged);

    delete old;
}

void MenuDialog::resetToRoot()
{
    while (crtMenu->parentMenu() != nullptr) {
        goBack();
    }
}

void MenuDialog::checkDescAtLastIndex()
{
    checkDescAtIndex(crtMenu->savedIndex());
}

void MenuDialog::selectIndex(int index)
{
    ui->listView->setCurrentIndex(ui->listView->model()->index(index, 0));
}

void MenuDialog::goToNav(BasicUiElement *taskPlot)
{
    MenuListModel *model = new TaskNavigationMenu(taskPlot,crtMenu);

    if (model != nullptr) {
        crtMenu = model;
        crtMenu->before(*this);

        disconnect(rowChangeConn);
        disconnect(dlgRowChangeConn);

        ui->listView->setModel(crtMenu);

        int row = 0;
        while(row != ui->listView->model()->rowCount() && crtMenu->typeForIndex(row) == MenuListModel::MenuType::Caption)row++;
        //this->ui->listView->setCurrentIndex(crtMenu->index(row, 0));

        ui->listView->setCurrentIndex(crtMenu->index(row));
        checkDescAtIndex(0);

        rowChangeConn = connect(ui->listView->selectionModel(), &QItemSelectionModel::currentRowChanged, crtMenu, &MenuListModel::rowChanged);
        dlgRowChangeConn = connect(ui->listView->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &MenuDialog::rowChanged);
    }
}

void MenuDialog::goToFAI(BasicUiElement *trianglePlot)
{
    MenuListModel *model = new FAINavigationMenu(trianglePlot,crtMenu);

    if (model != nullptr) {
        crtMenu = model;
        crtMenu->before(*this);

        disconnect(rowChangeConn);
        disconnect(dlgRowChangeConn);

        ui->listView->setModel(crtMenu);

        int row = 0;
        while(row != ui->listView->model()->rowCount() && crtMenu->typeForIndex(row) == MenuListModel::MenuType::Caption)row++;
        //this->ui->listView->setCurrentIndex(crtMenu->index(row, 0));

        ui->listView->setCurrentIndex(crtMenu->index(row));
        checkDescAtIndex(0);

        rowChangeConn = connect(ui->listView->selectionModel(), &QItemSelectionModel::currentRowChanged, crtMenu, &MenuListModel::rowChanged);
        dlgRowChangeConn = connect(ui->listView->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &MenuDialog::rowChanged);
    }
}

void MenuDialog::goToAirspace()
{
    MenuListModel *model = new AirspaceViolationMenu(crtMenu);

    crtMenu = model;
    crtMenu->before(*this);

    disconnect(rowChangeConn);
    disconnect(dlgRowChangeConn);

    ui->listView->setModel(crtMenu);

    int row = 0;
    while(row != ui->listView->model()->rowCount() && crtMenu->typeForIndex(row) == MenuListModel::MenuType::Caption)row++;
    ui->listView->setCurrentIndex(crtMenu->index(row));
    checkDescAtIndex(row);

    rowChangeConn = connect(ui->listView->selectionModel(), &QItemSelectionModel::currentRowChanged, crtMenu, &MenuListModel::rowChanged);
    dlgRowChangeConn = connect(ui->listView->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &MenuDialog::rowChanged);
}

void MenuDialog::gpioPressed(int btn)
{
    if (btn >= 1 && btn <= 3 && (property("demoRetiredButtons").toUInt() & (1u << btn))) return;
    if(!ApplicationManager::instance().isActiveWidget(this))return;

    int row = ui->listView->currentIndex().row();

    if (btn == ApplicationManager::instance().getDownButton()) {
        row++;
        if (row == ui->listView->model()->rowCount())
            row = 0;

        while(crtMenu->typeForIndex(row) == MenuListModel::MenuType::Caption)
        {
            row++;
            if (row >= ui->listView->model()->rowCount())
                row = 0;
        }

        if(row == 1)
            ui->listView->scrollToTop();


        ui->listView->setCurrentIndex(ui->listView->model()->index(row, 0));
    } else if (btn == ApplicationManager::instance().getUpButton()) {
        row--;

        if (row < 0)
            row = ui->listView->model()->rowCount() - 1;
        while(crtMenu->typeForIndex(row) == MenuListModel::MenuType::Caption)
        {
            row--;
            if (row < 0)
                row = ui->listView->model()->rowCount() - 1;
        }

        if(row == 1)
            ui->listView->scrollToTop();

        ui->listView->setCurrentIndex(ui->listView->model()->index(row, 0));
    } else if (btn == 4) {
        choicePressed(ui->listView->currentIndex());
    }
    if (btn == 1) {
        if (crtMenu->parentMenu() != nullptr) {
            goBack();
        } else if (mCloseOnRootBack) {
            hide();
        }
    }
}

void MenuDialog::gpioLongPressed(int btn)
{
    if(!ApplicationManager::instance().isActiveWidget(this))return;

    if(btn == 1)
    {
        resetToRoot();
        hide();
    }
}

void MenuDialog::gpioRepeatedPressed(int btn)
{
    if(btn == 2)
    {
        gpioPressed(2);
    }
}

void MenuDialog::rowChanged(const QModelIndex &current, const QModelIndex &previous)
{
    Q_UNUSED ( previous )
    checkDescAtIndex(current.row());
}

void MenuDialog::choicePressed(const QModelIndex &index)
{
    if (embeddedPresentation() && (!mRegistered || !ApplicationManager::instance().isActiveWidget(this))) return;
    int row = index.row();
    MenuListModel::MenuType type = crtMenu->typeForIndex(row);

    if (type == MenuListModel::MenuType::Choice) {
        crtMenu->execAtIndex(row, *this);
    } else if (type == MenuListModel::MenuType::List) {
        MenuListModel *model = crtMenu->modelForIndex(row);

        if (model != nullptr) {
            crtMenu = model;
            crtMenu->before(*this);

            disconnect(rowChangeConn);
            disconnect(dlgRowChangeConn);

            ui->listView->setModel(crtMenu);

            int row = 0;
            while(row != ui->listView->model()->rowCount() && crtMenu->typeForIndex(row) == MenuListModel::MenuType::Caption)row++;
            //this->ui->listView->setCurrentIndex(crtMenu->index(row, 0));

            ui->listView->setCurrentIndex(crtMenu->index(row));
            checkDescAtIndex(0);

            rowChangeConn = connect(ui->listView->selectionModel(), &QItemSelectionModel::currentRowChanged, crtMenu, &MenuListModel::rowChanged);
            dlgRowChangeConn = connect(ui->listView->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &MenuDialog::rowChanged);
        }
    } else if (crtMenu->parentMenu() != nullptr) {
        goBack();
    }
}

int MenuDialog::currentRow() const
{
    return ui->listView->currentIndex().row();
}

void MenuDialog::setRootMenu(MenuListModel *model)
{
    if (!model) return;
    crtMenu = model;
    disconnect(rowChangeConn);
    disconnect(dlgRowChangeConn);
    ui->listView->setModel(crtMenu);
    int row = 0;
    while (row != ui->listView->model()->rowCount() && crtMenu->typeForIndex(row) == MenuListModel::MenuType::Caption) row++;
    ui->listView->setCurrentIndex(crtMenu->index(row));
    checkDescAtIndex(row);
    rowChangeConn = connect(ui->listView->selectionModel(), &QItemSelectionModel::currentRowChanged, crtMenu, &MenuListModel::rowChanged);
    dlgRowChangeConn = connect(ui->listView->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &MenuDialog::rowChanged);
}

void MenuDialog::setupUI()
{
    applyMenuFont();
}

void MenuDialog::applyMenuFont()
{
    QFont menuFont(ApplicationManager::menuFontName());
    menuFont.setPixelSize(ApplicationManager::menuFontSize()); // Set size in pixels
    // NoAntialias is not optional here: the panel is 1 bpp, so antialiasing has
    // no greys to render into and only breaks up the glyphs.
    menuFont.setStyleStrategy(QFont::NoAntialias);
    qDebug()<<"setFont:"<<menuFont;
    ui->listView->setFont(menuFont);
    ui->descTextEdit->setFont(menuFont);
}

void MenuDialog::checkDescAtIndex(int index)
{
    QString desc = crtMenu->descAtIndex(index);

    if (!desc.isEmpty()) {
        ui->descTextEdit->setPlainText(desc);
        ui->descTextEdit->setVisible(true);
    } else {
        ui->descTextEdit->setPlainText("");
    }
}

void MenuDialog::updateOrientation()
{
    if(ApplicationManager::instance().landscapeMode())
    {
        // Landscape: screen is LCD_HEIGHT wide × LCD_WIDTH tall (400×300).
        // 10 px margin top and bottom; width reduced ~20% vs original 360.
        const int dlgW  = 288;                      // 360 × 0.8
        const int dlgH  = LCD_WIDTH - 20;           // 280  (10 px each side)
        const int listH = dlgH * 96 / 220;          // preserve original list/desc ratio → 122
        this->setFixedSize(embeddedPresentation() ? LCD_HEIGHT : dlgW, embeddedPresentation() ? LCD_WIDTH : dlgH);
        move(embeddedPresentation() ? 0 : (LCD_HEIGHT - dlgW) / 2, embeddedPresentation() ? 0 : 10);
        ui->menuPanel->setGeometry(embeddedPresentation() ? 56 : 0, embeddedPresentation() ? 10 : 0, dlgW, dlgH);
        this->ui->listView->resize(dlgW, listH);
        this->ui->descTextEdit->resize(dlgW - 2, dlgH - listH - 2);
        this->ui->descTextEdit->move(1, listH);
    }
    else
    {
        // Portrait: screen is LCD_WIDTH wide × LCD_HEIGHT tall (300×400).
        // 25 px margin top and bottom; width reduced ~20% vs original 220.
        const int dlgW  = 220;
        const int dlgH  = LCD_HEIGHT - 50;          // 350  (25 px each side)
        const int listH = dlgH * 160 / 300;         // preserve original list/desc ratio → 186
        this->setFixedSize(embeddedPresentation() ? LCD_WIDTH : dlgW, embeddedPresentation() ? LCD_HEIGHT : dlgH);
        move(embeddedPresentation() ? 0 : (LCD_WIDTH - dlgW) / 2, embeddedPresentation() ? 0 : 25);
        ui->menuPanel->setGeometry(embeddedPresentation() ? 40 : 0, embeddedPresentation() ? 25 : 0, dlgW, dlgH);
        this->ui->listView->resize(dlgW, listH);
        this->ui->descTextEdit->resize(dlgW - 2, dlgH - listH - 2);
        this->ui->descTextEdit->move(1, listH);
    }
}

void MenuDialog::showEvent(QShowEvent *event)
{
    if (mRegistered) { updateOrientation(); return; }
    // Accepted embedded activation already holds a reservation, including
    // restoration routed through the parent's Show filter. Recheck defensively.
    if (!canActivateEmbedded()) {
        hide();
        return;
    }
    mRegistered = true;

    if (mCloseOnRootBack && crtMenu) {
        int row = 0;
        while (row != ui->listView->model()->rowCount() && crtMenu->typeForIndex(row) == MenuListModel::MenuType::Caption) row++;
        ui->listView->setCurrentIndex(crtMenu->index(row));
        checkDescAtIndex(row);
    }

    connect(&HardwareManager::instance(),&HardwareManager::gpioPressed,this,&MenuDialog::gpioPressed);
    connect(&HardwareManager::instance(),&HardwareManager::gpioLongPressed,this,&MenuDialog::gpioLongPressed);
    connect(&HardwareManager::instance(),&HardwareManager::gpioRepeatedPressed,this,&MenuDialog::gpioRepeatedPressed);
    ApplicationManager::instance().pushNewWidget(this);
    updateOrientation();
    ui->descTextEdit->setFixedWidth(ui->menuPanel->width()-2);
    ui->descTextEdit->setCursorWidth(0);
    ui->listView->setFixedWidth(ui->menuPanel->width());
    if (embeddedPresentation()) { raise(); ui->listView->setFocus(Qt::OtherFocusReason); }
    QWidget::showEvent(event);
}

void MenuDialog::hideEvent(QHideEvent *event)
{
    // Ancestor hides bypass setVisible. Make the child explicitly hidden so
    // ancestor restoration cannot bypass our reserved transaction on Show.
    const bool ancestorHide = embeddedPresentation() && mVisibilityPhase == VisibilityPhase::Visible;
    const bool replacingChild = embeddedPresentation() && mVisibilityPhase == VisibilityPhase::ReplacingChild;
    if (ancestorHide) {
        mVisibilityPhase = VisibilityPhase::Hiding;
    }
    if (ancestorHide || replacingChild) QDialog::setVisible(false);
    // An ancestor hide dismisses an embedded Analytics screen. It must not
    // auto-show/recalculate before this menu registers again on host restore.
    if (embeddedPresentation()) {
        dismissEmbeddedDialogs();
        // Preserve synchronous finished delivery before Qt hides descendants.
        // An enclosing child show/close must finish before we retire that child.
        if (!replacingChild) reconcileEmbeddedDialogs();
    }
    unregisterMenu();
    QWidget::hideEvent(event);
    // Parent Show can have occurred inside the base hide's HideToParent callback
    // while we still owned Hiding. Finish through the same intent/parent check
    // as an explicit transaction, rather than blindly assigning Suspended.
    if (ancestorHide) reconcileVisibility();
}
