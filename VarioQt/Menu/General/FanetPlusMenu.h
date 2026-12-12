#ifndef FANETPLUSMENU_H
#define FANETPLUSMENU_H

#include "MenuListModel.h"
#include <QTimer>

/* General -> Traffic: the ADS-L/FANET radio on the vario board (ESP32 +
   SX1262). It receives all the time; transmitting is switched by whether
   VarioQt forwards it the GNSS fix. */
class FanetPlusMenu : public MenuListModel
{
    Q_OBJECT
public:
    FanetPlusMenu(MenuListModel *parentMenu = nullptr,
             QObject *parent = Q_NULLPTR);

    int rowCount(const QModelIndex &parent) const Q_DECL_OVERRIDE;
    MenuType typeForIndex(int index) const Q_DECL_OVERRIDE;
    void execAtIndex(int index, MenuDialog &menuDialog) Q_DECL_OVERRIDE;
    const QString descAtIndex(int index) const Q_DECL_OVERRIDE;

protected:
    const QString captionForIndex(int index) const Q_DECL_OVERRIDE;
    enum
    {
        RadioStatus,
        AdslTransmit,
        FanetTransmit,
        Receive,
        FanetName,
        About,
        MenuBack
    };

private:
    QString aboutText() const;
    QString switchText(bool wanted, bool onBoard) const;
    QTimer mRefresh;    // "present" also has to turn into "no answer"
private slots:
    void updateData();
};
#endif // FANETPLUSMENU_H
