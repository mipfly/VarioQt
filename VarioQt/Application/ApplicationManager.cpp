#include "ApplicationManager.h"

#include <QFontDatabase>
#include <QApplication>
#include <QDebug>

ApplicationManager::ApplicationManager(QObject *parent) : QObject(parent)
{

}

void ApplicationManager::init()
{
    QApplication::setOrganizationName("Techswarm");
    QApplication::setOrganizationDomain("techswarm.ro");
    QApplication::setApplicationName("VarioQt2");
    qDebug()<<"Loading fonts";
    if(QFontDatabase::addApplicationFont("resources/fonts/PixelOperator.ttf") == -1)
    {
        qDebug()<<"Error loading font PixelOperator.ttf!";
    }
    if(QFontDatabase::addApplicationFont("resources/fonts/PixelOperator8.ttf") == -1)
    {
        qDebug()<<"Error loading font PixelOperator8.ttf!";
    }
}

QString ApplicationManager::menuFontName()
{
    return QString("Pixel Operator");
}

int ApplicationManager::menuFontSize()
{
    return 12;
}
