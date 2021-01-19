#include "mainwebbuilderwindow.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    MainWebBuilderWindow w;
    w.show();

    return a.exec();
}
