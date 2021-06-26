#ifndef TELEMETRYMENU_H
#define TELEMETRYMENU_H

#include "MenuListModel.h"

class TelemetryMenu : public MenuListModel
{
    Q_OBJECT
public:
    TelemetryMenu(MenuListModel *parentMenu = nullptr,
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
        GpsEnabled,
        PovEnabled,
        Lk8exEnabled,
        Lxwp0Enabled,
        FanetPlusEnabled,
        GpsPostscale,
        VarioPostscale,
        MenuBack
    };
};
#endif // TELEMETRYMENU_H
