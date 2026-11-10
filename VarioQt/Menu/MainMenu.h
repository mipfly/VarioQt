#ifndef MAINMENU_H
#define MAINMENU_H

#include "MenuListModel.h"

class MainMenu : public MenuListModel
{
    Q_OBJECT
public:
    MainMenu(const MenuDialog &menuDialog,
             MenuListModel *parentMenu = nullptr,
             QObject *parent = Q_NULLPTR);

    int rowCount(const QModelIndex &parent) const Q_DECL_OVERRIDE;
    MenuType typeForIndex(int index) const Q_DECL_OVERRIDE;
    void before(MenuDialog &menuDialog) Q_DECL_OVERRIDE;

    void execAtIndex(int index, MenuDialog &menuDialog) Q_DECL_OVERRIDE;
    MenuListModel* modelForIndex(int index) Q_DECL_OVERRIDE;

    const QString descAtIndex(int index) const Q_DECL_OVERRIDE;

signals:
    void resetTimer();
protected:
    const QString captionForIndex(int index) const Q_DECL_OVERRIDE;

private:
    const MenuDialog &menuDialog;

private:
    enum
    {
        Sound,
        General,
        Navigation,
        Task,
        Flights,
        Avionics,
        About,
        TurnOff,
        Demo
    };
};

#endif // MAINMENU_H
