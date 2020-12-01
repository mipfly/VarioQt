#ifndef APPLICATIONMANAGER_H
#define APPLICATIONMANAGER_H

#include <QObject>

class ApplicationManager : public QObject
{
    Q_OBJECT
    explicit ApplicationManager(QObject *parent = nullptr);
    virtual ~ApplicationManager() {}
public:
    static ApplicationManager & instance()
    {
        static ApplicationManager instance;
        return instance;
    }
    static void init();
    static QString menuFontName();
    static int menuFontSize();

signals:

public slots:
};

#endif // APPLICATIONMANAGER_H
