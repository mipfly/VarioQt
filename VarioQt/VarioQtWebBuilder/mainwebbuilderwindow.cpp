#include "mainwebbuilderwindow.h"
#include "ui_mainwebbuilderwindow.h"

#include <QDebug>
#include <QMouseEvent>

MainWebBuilderWindow::MainWebBuilderWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWebBuilderWindow)
{
    ui->setupUi(this);

    QPalette pal = ui->screen->palette();
    pal.setColor(QPalette::Background, Qt::lightGray);
    ui->screen->setAutoFillBackground(true);
    ui->screen->setPalette(pal);

    UiElementDescriptor desc;
    desc.possition = QPoint(0,0);
    desc.height = 50;
    desc.with = 80;
    desc.caption = "Test";
    desc.valueHeight = 22;
    desc.border = true;
    mb = new MagicBox(desc,ui->screen);
    mb->setValue("1000");
    mb->setUnit("m");
    widgetList.append((QWidget*)mb);

    desc.possition = QPoint(120,0);
    desc.height = 50;
    desc.with = 80;
    desc.caption = "Test";
    desc.valueHeight = 22;
    mb = new MagicBox(desc,ui->screen);
    mb->setValue("1000");
    mb->setUnit("m");
    widgetList.append((QWidget*)mb);

    desc.possition = QPoint(120,50);
    desc.height = 50;
    desc.with = 80;
    desc.caption = "Test";
    desc.valueHeight = 22;
    mb = new MagicBox(desc,ui->screen);
    mb->setValue("1000");
    mb->setUnit("m");
    widgetList.append((QWidget*)mb);

    desc.possition = QPoint(120,50);
    desc.height = 50;
    desc.with = 80;
    desc.caption = "Test";
    desc.valueHeight = 22;
    mb = new MagicBox(desc,ui->screen);
    mb->setValue("1000");
    mb->setUnit("m");
    widgetList.append((QWidget*)mb);

    desc.possition = QPoint(120,50);
    desc.height = 50;
    desc.with = 80;
    desc.caption = "Test";
    desc.valueHeight = 22;
    mb = new MagicBox(desc,ui->screen);
    mb->setValue("1000");
    mb->setUnit("m");
    widgetList.append((QWidget*)mb);

    desc.possition = QPoint(120,50);
    desc.height = 50;
    desc.with = 80;
    desc.caption = "Test";
    desc.valueHeight = 22;
    mb = new MagicBox(desc,ui->screen);
    mb->setValue("1000");
    mb->setUnit("m");
    widgetList.append((QWidget*)mb);
}

MainWebBuilderWindow::~MainWebBuilderWindow()
{
    delete ui;
}

bool MainWebBuilderWindow::colides(QWidget * actionWidget, QPoint targetPoint)
{
    //first check if we are not outside of parent window
    if(colidesLeft(actionWidget,targetPoint))return true;
    if(colidesRight(actionWidget,targetPoint))return true;
    if(colidesTop(actionWidget,targetPoint))return true;
    if(colidesBottom(actionWidget,targetPoint))return true;
    return false;
}

bool MainWebBuilderWindow::colidesWidget(QWidget * actionWidget, QPoint targetPoint)
{
    //w is rect 1
    //actiomWidget is rect 2 possitioned at targetPoint
    foreach (QWidget *w, widgetList) {
        if(w!=actionWidget)
        {
            if(     w->x()<targetPoint.x() + actionWidget->width() &&
                    w->x()+w->width() > targetPoint.x() &&
                    w->y() < targetPoint.y() + actionWidget->height() &&
                    w->y() + w->height() > targetPoint.y()
                    )return true;
        }
    }
    return false;
}

bool MainWebBuilderWindow::colidesLeft(QWidget * actionWidget, QPoint targetPoint)
{
    if(targetPoint.x()<0)return true;
    return false;
}

bool MainWebBuilderWindow::colidesRight(QWidget * actionWidget, QPoint targetPoint)
{
    if(targetPoint.x()+actionWidget->width()>ui->screen->width())return true;
    return false;
}

bool MainWebBuilderWindow::colidesTop(QWidget * actionWidget, QPoint targetPoint)
{
    if(targetPoint.y()<0)return true;
    return false;
}

bool MainWebBuilderWindow::colidesBottom(QWidget * actionWidget, QPoint targetPoint)
{
    if(targetPoint.y()+actionWidget->height()>ui->screen->height())return true;
    return false;
}

void MainWebBuilderWindow::mousePressEvent(QMouseEvent *event){
    //qDebug() << event->pos() - ui->screen->pos();
    actionWidget = childAt(event->pos());
    dragOffset = event->pos() - ui->screen->pos() - actionWidget->pos();
    lastGood = actionWidget->pos();

    if(actionWidget->width()-dragOffset.x() < 20 && actionWidget->height()-dragOffset.y()<20)
    {
        mResize = true;
        this->setCursor(Qt::SizeFDiagCursor);
    }
    else
    {
        mResize = false;
        this->setCursor(Qt::ClosedHandCursor);
    }
}

void MainWebBuilderWindow::mouseReleaseEvent(QMouseEvent *event){
    //qDebug() << event->pos() - ui->screen->pos();
    actionWidget = nullptr;
    this->setCursor(Qt::ArrowCursor);
}

void MainWebBuilderWindow::addToUniqueList(QList<int> &list,int item)
{
    foreach (int li, list) {
       if(li == item)return;
    }
    list.append(item);
}

void MainWebBuilderWindow::computeGridLists(QWidget * actionWidget)
{
    snapX.clear();
    snapY.clear();
    foreach (QWidget *w, widgetList) {
        if(w != actionWidget)
        {
            addToUniqueList(snapX,w->x());
            addToUniqueList(snapX,w->x()+w->width());
            addToUniqueList(snapY,w->y());
            addToUniqueList(snapY,w->y()+w->height());
        }
    }
}

void MainWebBuilderWindow::mouseMoveEvent(QMouseEvent *event){
    if(actionWidget!=nullptr && !mResize)
    {
        QPoint targetPos = event->pos() - ui->screen->pos() - dragOffset;
        QPoint bullsEye = targetPos;
        if(!colides(actionWidget,targetPos) && ! colidesWidget(actionWidget,targetPos))
        {
            actionWidget->move(event->pos() - ui->screen->pos() - dragOffset);
            lastGood = actionWidget->pos();
        }
        else
        {
            int bailOut = 0;
            do
            {
                bailOut++;
                if(colidesLeft(actionWidget,targetPos))targetPos+=QPoint(1,0);
                if(colidesRight(actionWidget,targetPos))targetPos-=QPoint(1,0);
                if(colidesTop(actionWidget,targetPos))targetPos+=QPoint(0,1);
                if(colidesBottom(actionWidget,targetPos))targetPos-=QPoint(0,1);
            }while(targetPos != bullsEye && bailOut<120);

            if(!colidesWidget(actionWidget,targetPos))
            {
                actionWidget->move(targetPos);
                lastGood = actionWidget->pos();
            }
            else
            {
                //move last good twards the target
                int bailOut = 0;
                QPoint lastGoodIntermediate = lastGood;
                QPoint lastGoodX,lastGoodY;
                do
                {
                    lastGoodX = lastGoodIntermediate;
                    bailOut++;
                    if(lastGoodIntermediate.x()>targetPos.x())lastGoodIntermediate-=QPoint(1,0);
                    if(lastGoodIntermediate.x()<targetPos.x())lastGoodIntermediate+=QPoint(1,0);
                }while(!colidesWidget(actionWidget,lastGoodIntermediate) && bailOut < 100);

                bailOut = 0;
                lastGoodIntermediate = lastGood;
                do
                {
                    lastGoodY = lastGoodIntermediate;
                    bailOut++;
                    if(lastGoodIntermediate.y()>targetPos.y())lastGoodIntermediate-=QPoint(0,1);
                    if(lastGoodIntermediate.y()<targetPos.y())lastGoodIntermediate+=QPoint(0,1);
                }while(!colidesWidget(actionWidget,lastGoodIntermediate) && bailOut < 100);

                lastGood = QPoint(lastGoodX.x(),lastGoodY.y());

                actionWidget->move(lastGood);
                lastGood = actionWidget->pos();
            }

        }
        if(QGuiApplication::keyboardModifiers().testFlag(Qt::ControlModifier))
        {
            computeGridLists(actionWidget);
            //align y
            //align top
            int yError = 10;
            foreach(int snap, snapY)
            {
                if(abs(actionWidget->y() - snap)<yError &&
                        !colides(actionWidget,QPoint(actionWidget->x(),snap)) &&
                        !colidesWidget(actionWidget,QPoint(actionWidget->x(),snap))
                        )
                {
                    actionWidget->move(QPoint(actionWidget->x(),snap));
                    lastGood = actionWidget->pos();
                    yError = abs(actionWidget->y() - snap);
                }

            }
            foreach(int snap, snapY)
            {
                if(abs(actionWidget->y()+actionWidget->height() - snap)<yError &&
                        !colides(actionWidget,QPoint(actionWidget->x(),snap - actionWidget->height())) &&
                        !colidesWidget(actionWidget,QPoint(actionWidget->x(),snap - actionWidget->height()))
                        )
                {
                    actionWidget->move(QPoint(actionWidget->x(),snap - actionWidget->height()));
                    lastGood = actionWidget->pos();
                    yError = abs(actionWidget->y()+actionWidget->height() - snap);
                }
            }

            int xError = 10;
            foreach(int snap, snapX)
            {
                if(abs(actionWidget->x() - snap)<xError &&
                        !colides(actionWidget,QPoint(snap,actionWidget->y())) &&
                        !colidesWidget(actionWidget,QPoint(snap,actionWidget->y()))
                        )
                {
                    actionWidget->move(QPoint(snap,actionWidget->y()));
                    lastGood = actionWidget->pos();
                    xError = abs(actionWidget->x() - snap);
                }

            }

            foreach(int snap, snapX)
            {
                if(abs(actionWidget->x()+actionWidget->width() - snap)<xError &&
                        !colides(actionWidget,QPoint(snap - actionWidget->width(),actionWidget->y())) &&
                        !colidesWidget(actionWidget,QPoint(snap - actionWidget->width(),actionWidget->y()))
                        )
                {
                    actionWidget->move(QPoint(snap - actionWidget->width(),actionWidget->y()));
                    lastGood = actionWidget->pos();
                    xError = abs(actionWidget->x()+actionWidget->width() - snap);
                }
            }

        }
    }
    if(actionWidget!=nullptr && mResize)
    {
        QPoint targetPos = event->pos() - ui->screen->pos();
        ((MagicBox*)actionWidget)->setWidth(targetPos.x() - actionWidget->x());
        ((MagicBox*)actionWidget)->setHeight(targetPos.y() - actionWidget->y());
        actionWidget->repaint();
    }
}
