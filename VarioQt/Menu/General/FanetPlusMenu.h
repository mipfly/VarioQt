#ifndef FANETPLUSMENU_H
#define FANETPLUSMENU_H

#include "MenuListModel.h"

class FanetPlusMenu : public MenuListModel
{
    Q_OBJECT
public:
    FanetPlusMenu(MenuListModel *parentMenu = nullptr,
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
        PowerEnabled,
        ReceiveEnabled,
        FlarmEnabled,
        About,
        MenuBack
    };

private slots:
    void updateData();
};
#endif // FANETPLUSMENU_H
