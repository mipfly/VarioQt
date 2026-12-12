#ifndef BOOTLOADERMENU_H
#define BOOTLOADERMENU_H

#include "MenuListModel.h"
#include "Ui/Warning.h"

#include "Utils/MagnetometerCompensation.h"

class MenuDialog;

class BootloaderMenu : public MenuListModel
{
    Q_OBJECT
public:
    BootloaderMenu(MenuListModel *parentMenu = nullptr,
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
        FlashStandard,
        GyroCal,
        AccelCal,
        ShowCal,
        ResetGyroCal,
        ResetAccelCal,
        CalibrateMag,
        SensorDump,
        MenuBack
    };
private:
    MagnetometerCompensation magComp;

private slots:
    void handleCompensation(const Eigen::Vector3f &hardIronOffset, const Eigen::Matrix3f &softIronMatrix);
};

#endif // BOOTLOADERMENU_H
