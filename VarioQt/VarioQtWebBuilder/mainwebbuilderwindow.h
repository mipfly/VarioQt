#ifndef MAINWEBBUILDERWINDOW_H
#define MAINWEBBUILDERWINDOW_H

#include <QMainWindow>
#include "Ui/MagicBox.h"

namespace Ui {
class MainWebBuilderWindow;
}

class MainWebBuilderWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWebBuilderWindow(QWidget *parent = 0);
    ~MainWebBuilderWindow();

private:
    Ui::MainWebBuilderWindow *ui;
    MagicBox *mb;
    void mouseMoveEvent(QMouseEvent *event);
    void mousePressEvent(QMouseEvent *event);

    QWidget *actionWidget = nullptr;
    QPoint dragOffset;
    QPoint lastGood;

    QList<QWidget*> widgetList;
    void mouseReleaseEvent(QMouseEvent *event);
    bool colides(QWidget *actionWidget, QPoint targetPoint);
    bool colidesLeft(QWidget *actionWidget, QPoint targetPoint);
    bool colidesTop(QWidget *actionWidget, QPoint targetPoint);
    bool colidesRight(QWidget *actionWidget, QPoint targetPoint);
    bool colidesBottom(QWidget *actionWidget, QPoint targetPoint);
    bool colidesWidget(QWidget *actionWidget, QPoint targetPoint);
};

#endif // MAINWEBBUILDERWINDOW_H
