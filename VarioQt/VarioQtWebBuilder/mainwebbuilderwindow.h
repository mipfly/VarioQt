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
};

#endif // MAINWEBBUILDERWINDOW_H
