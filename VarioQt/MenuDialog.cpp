#include "MenuDialog.h"
#include "ui_MenuDialog.h"

#include "GlobalDefines.h"

#include <QFont>
#include <QDebug>

#include "Application/ApplicationManager.h"
#include "Hardware/HardwareManager.h"

#include "Menu/Task/TaskNavigationMenu.h"
#include "Menu/Task/FaiNavigationMenu.h"
#include "Menu/Map/AirspaceViolationMenu.h"

MenuDialog::MenuDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::MenuDialog),
    rootMenu(*this ,nullptr, this),
    crtMenu(&rootMenu)
{
    ui->setupUi(this);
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
    delete ui;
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
        this->setFixedSize(dlgW, dlgH);
        move((LCD_HEIGHT - dlgW) / 2, 10);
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
        this->setFixedSize(dlgW, dlgH);
        move((LCD_WIDTH - dlgW) / 2, 25);
        this->ui->listView->resize(dlgW, listH);
        this->ui->descTextEdit->resize(dlgW - 2, dlgH - listH - 2);
        this->ui->descTextEdit->move(1, listH);
    }
}

void MenuDialog::showEvent(QShowEvent *event)
{
    updateOrientation();

    connect(&HardwareManager::instance(),&HardwareManager::gpioPressed,this,&MenuDialog::gpioPressed);
    connect(&HardwareManager::instance(),&HardwareManager::gpioLongPressed,this,&MenuDialog::gpioLongPressed);
    connect(&HardwareManager::instance(),&HardwareManager::gpioRepeatedPressed,this,&MenuDialog::gpioRepeatedPressed);
    ApplicationManager::instance().pushNewWidget(this);
    ui->descTextEdit->setFixedWidth(width()-2);
    ui->descTextEdit->setCursorWidth(0);
    ui->listView->setFixedWidth(width());
    QWidget::showEvent(event);
}

void MenuDialog::hideEvent(QHideEvent *event)
{
    disconnect(&HardwareManager::instance(),&HardwareManager::gpioPressed,this,&MenuDialog::gpioPressed);
    disconnect(&HardwareManager::instance(),&HardwareManager::gpioLongPressed,this,&MenuDialog::gpioLongPressed);
    disconnect(&HardwareManager::instance(),&HardwareManager::gpioRepeatedPressed,this,&MenuDialog::gpioRepeatedPressed);
    ApplicationManager::instance().deleteWidget(this);
    QWidget::hideEvent(event);
}
