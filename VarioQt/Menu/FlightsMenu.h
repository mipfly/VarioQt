#ifndef FLIGHTSMENU_H
#define FLIGHTSMENU_H

#include "MenuListModel.h"

#include "Utils/IgcFileList.h"
#include "Connectivity/IgcUploader.h"

class FlightsMenu : public MenuListModel
{
    Q_OBJECT
public:
    FlightsMenu(MenuListModel *parentMenu = nullptr,
             QObject *parent = Q_NULLPTR);

    int rowCount(const QModelIndex &parent) const Q_DECL_OVERRIDE;
    MenuType typeForIndex(int index) const Q_DECL_OVERRIDE;
    void before(MenuDialog &menuDialog) Q_DECL_OVERRIDE;

    MenuListModel* modelForIndex(int index) Q_DECL_OVERRIDE;

    const QString descAtIndex(int index) const Q_DECL_OVERRIDE;

protected:
    const QString captionForIndex(int index) const Q_DECL_OVERRIDE;

private slots:
    void messageReceived(QString msg, QString capt);
    void progressReceived(QString step);
private:
    friend class FlightActionsMenu;
    void executeFlightAction(QString filename, int action, MenuDialog &menuDialog);

    IgcFileList mFlights;
    QStringList mFlightNameList;
    QStringList mFlightNameListWithExtension;
    IGCUploader mIgcUploader;
    const QString flightSummaryjson(QString jsonfile) const;

    const QString flightSummary(QString filePath) const;
};

#endif // FLIGHTSMENU_H
