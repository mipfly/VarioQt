#include "mainwebbuilderwindow.h"
#include "ui_mainwebbuilderwindow.h"

#include <QDebug>
#include <QMouseEvent>

MainWebBuilderWindow::MainWebBuilderWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWebBuilderWindow)
{
    ui->setupUi(this);

    UiElementDescriptor desc;
    desc.possition = QPoint(0,0);
    desc.height = 50;
    desc.with = 120;
    desc.caption = "Test";
    desc.valueHeight = 22;
    mb = new MagicBox(desc,ui->screen);
    mb->setValue("1000");
    mb->setUnit("m");


    desc.possition = QPoint(120,0);
    desc.height = 50;
    desc.with = 120;
    desc.caption = "Test";
    desc.valueHeight = 22;
    mb = new MagicBox(desc,ui->screen);
    mb->setValue("1000");
    mb->setUnit("m");
}

MainWebBuilderWindow::~MainWebBuilderWindow()
{
    delete ui;
}

void MainWebBuilderWindow::mousePressEvent(QMouseEvent *event){
    //qDebug() << event->pos() - ui->screen->pos();
    actionWidget = childAt(event->pos());
}

void MainWebBuilderWindow::mouseReleaseEvent(QMouseEvent *event){
    //qDebug() << event->pos() - ui->screen->pos();
    actionWidget = nullptr;
}

void MainWebBuilderWindow::mouseMoveEvent(QMouseEvent *event){
    if(actionWidget!=nullptr)
    {
        actionWidget->move(event->pos() - ui->screen->pos());
    }
}
