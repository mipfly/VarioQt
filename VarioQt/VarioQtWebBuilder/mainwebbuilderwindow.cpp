#include "mainwebbuilderwindow.h"
#include "ui_mainwebbuilderwindow.h"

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
    mb = new MagicBox(desc,this);
    mb->setValue("1000");
    mb->setUnit("m");
}

MainWebBuilderWindow::~MainWebBuilderWindow()
{
    delete ui;
}
