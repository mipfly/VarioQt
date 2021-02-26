#ifndef UNITINPUTMENU_H
#define UNITINPUTMENU_H

#include "MenuListModel.h"

class UnitInputMenu : public MenuListModel
{
    Q_OBJECT
public:
    UnitInputMenu(MenuListModel *parentMenu = nullptr,
                  QObject *parent = Q_NULLPTR);

    int rowCount(const QModelIndex &parent) const Q_DECL_OVERRIDE;
    MenuType typeForIndex(int index) const Q_DECL_OVERRIDE;
    void before(MenuDialog &menuDialog) Q_DECL_OVERRIDE;

    void execAtIndex(int index, MenuDialog &menuDialog) Q_DECL_OVERRIDE;
    MenuListModel* modelForIndex(int index) Q_DECL_OVERRIDE;

    const QString descAtIndex(int index) const Q_DECL_OVERRIDE;

protected:
    const QString captionForIndex(int index) const Q_DECL_OVERRIDE;
    enum
    {
        Speed,
        VerticalSpeed,
        MenuDistance,
        MenuHeight,
        MenuCoord,
        MenuBack
    };
};

#endif // UNITINPUTMENU_H
