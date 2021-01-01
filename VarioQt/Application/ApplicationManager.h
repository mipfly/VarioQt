#ifndef APPLICATIONMANAGER_H
#define APPLICATIONMANAGER_H

#include <QObject>

class ApplicationManager : public QObject
{
    Q_OBJECT
    explicit ApplicationManager(QObject *parent = nullptr);
    virtual ~ApplicationManager() {}
    QList<QWidget *> mOrderedWindgetList;
public:
    static ApplicationManager & instance()
    {
        static ApplicationManager instance;
        return instance;
    }
    static void init();
    static QString menuFontName();
    static int menuFontSize();

    void pushNewWidget(QWidget *wdg);
    void deleteWidget(QWidget *wdg);
    QWidget *getLastWidget();
    bool isActiveWidget(QWidget *wdg);
signals:

public slots:
};

#endif // APPLICATIONMANAGER_H
