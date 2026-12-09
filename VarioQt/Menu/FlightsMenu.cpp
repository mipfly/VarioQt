#include "FlightsMenu.h"

#include "Ui/ChooseInput.h"
#include "Ui/Warning.h"
#include "Utils/FileUtils.h"
#include "MenuDialog.h"
#include <QFileInfo>
#include "Connectivity/AccountConnectionManager.h"
#include "Ui/FlightAnalyticsDialog.h"
#include "Utils/FlightSummary.h"
#include "Utils/FlightSummaryLog.h"
#include "Application/SimulationPolicy.h"

// MenuDialog deletes child models when restoring their parent. The QObject
// parent also ensures cleanup if FlightsMenu is destroyed while the child is active.
class FlightActionsMenu : public MenuListModel
{
public:
    FlightActionsMenu(FlightsMenu *flights, QString filename)
        : MenuListModel(flights, flights), mFlights(flights), mFilename(filename) {}
    int rowCount(const QModelIndex &parent) const override
    {
        return parent.isValid() ? 0 : (SimulationPolicy::replayActionAvailable() ? 5 : 4);
    }
    MenuType typeForIndex(int index) const override { return index == rowCount(QModelIndex()) - 1 ? Back : Choice; }
    void before(MenuDialog &menuDialog) override { Q_UNUSED(menuDialog) }
    const QString descAtIndex(int index) const override
    {
        Q_UNUSED(index)
        return mFilename;
    }
    void execAtIndex(int index, MenuDialog &menuDialog) override
    {
        // Dispatch may delete this model via goBack. No member access afterward.
        mFlights->executeFlightAction(mFilename, actionForRow(index), menuDialog);
    }
protected:
    const QString captionForIndex(int index) const override
    {
        switch (actionForRow(index)) {
        case 0: return tr("Analytics");
        case 1: return SimulationPolicy::replayActionCaption();
        case 2: return tr("Delete");
        case 3: return tr("Upload");
        case 4: return tr("Back");
        default: return QString();
        }
    }
private:
    // Rows after Analytics shift up by one when the platform has no Replay action;
    // the action codes themselves (0 Analytics, 1 Replay, 2 Delete, 3 Upload, 4 Back) are fixed.
    static int actionForRow(int row) { return (row >= 1 && !SimulationPolicy::replayActionAvailable()) ? row + 1 : row; }
    FlightsMenu *mFlights;
    const QString mFilename;
};

FlightsMenu::FlightsMenu(MenuListModel *parentMenu, QObject *parent)
    : MenuListModel(parentMenu, parent ? parent : parentMenu), mFlights("flights")
{
    mFlightNameList = mFlights.files(false);
     mFlightNameListWithExtension = mFlights.files(true);
    connect(&mIgcUploader,SIGNAL(message(QString,QString)),this,SLOT(messageReceived(QString,QString)));
    connect(&mIgcUploader,SIGNAL(progress(QString)),this,SLOT(progressReceived(QString)));
}

int FlightsMenu::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : mFlightNameList.count() + 1;
}

const QString FlightsMenu::captionForIndex(int index) const
{
    if(index>=mFlightNameList.count())return QString(tr("Back"));
    else return mFlightNameList.at(index);
}

MenuListModel::MenuType FlightsMenu::typeForIndex(int index) const
{
    if(index>=mFlightNameList.count())return Back;
    else return List;
}

void FlightsMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void FlightsMenu::executeFlightAction(QString filename, int action, MenuDialog &menuDialog)
{
    // Use a filename value, never a model index across nested modal dialogs.
    if (!mFlightNameListWithExtension.contains(filename))
        return;
    const QString path = "flights/" + filename;
    if (action == 0) {
        // Keep the selected-flight action model and MenuDialog visible underneath.
        // The dialog owns its resolved path; its application-owned job survives
        // view closure without retaining this menu or nesting an event loop.
        auto *analytics = new FlightAnalyticsDialog(path, &menuDialog, nullptr,
            menuDialog.embeddedPresentation() ? FlightAnalyticsDialog::Presentation::Embedded
                                              : FlightAnalyticsDialog::Presentation::Standalone);
        analytics->setAttribute(Qt::WA_DeleteOnClose);
        if (menuDialog.embeddedPresentation()) menuDialog.presentEmbeddedDialog(analytics);
        else analytics->show();
        return;
    }
    if (action == 1) {
        SimulationPolicy::replayActionRequested();
        return;
    }
    if (action == 2) {
        ChooseInput ci;
        ci.setCaption(tr("Delete"));
        ci.setValue(tr("Confirm?"));
        ci.setChouse1(tr("Cancel"));
        ci.setChouse3(tr("Ok"));
        ci.exec();
        if (ci.choice() != 3)
            return;
        const int row = mFlightNameListWithExtension.indexOf(filename);
        if (row < 0)
            return;
        FileUtils::remove(path);
        // FileUtils has no result; retain the row if removal failed.
        if (QFileInfo::exists(path)) {
            Warning::showWarning(tr("Delete"), tr("Unable to delete flight"), 3);
            return;
        }
        beginRemoveRows(QModelIndex(), row, row);
        mFlightNameList.removeAt(row);
        mFlightNameListWithExtension.removeAt(row);
        endRemoveRows();
        // Restores a bounded saved selection and deletes the action model.
        menuDialog.goBack();
        return;
    }
    if (action == 3) {
        ChooseInput ci;
        ci.setCaption(tr("Upload"));
        ci.setValue(tr("Target?"));
        ci.setChouse1(tr("Cloud"));
        ci.setChouse2(tr("XCCont."));
        ci.setChouse3(tr("Cancel"));
        ci.exec();
        const int target = ci.choice();
        // Cancel, long-press cancellation, and any other dismissal are inert.
        if (target != 1 && target != 2)
            return;
        if (!mFlightNameListWithExtension.contains(filename))
            return;
        AccountConnectionManager acm;
        mIgcUploader.setUserId(acm.accountId());
        mIgcUploader.setUserKey(acm.accountKey());
        mIgcUploader.setFilename(path);
        mIgcUploader.upload(target == 2);
        emit dataChanged(this->index(0), this->index(mFlightNameList.count()));
    }
}

MenuListModel *FlightsMenu::modelForIndex(int index)
{
    if (index < 0 || index >= mFlightNameListWithExtension.count())
        return nullptr;
    return new FlightActionsMenu(this, mFlightNameListWithExtension.at(index));
}

const QString FlightsMenu::descAtIndex(int index) const
{
    if(index >= 0 && index<mFlightNameList.count()) {
        return flightSummary("flights/" + mFlightNameListWithExtension.at(index));
    }
     return QString();
}

void FlightsMenu::messageReceived(QString msg, QString capt)
{
    Warning::showWarning(capt,msg,3);
}

void FlightsMenu::progressReceived(QString step)
{
    // Short-lived: the upload has several stages that can each stall, so show
    // which one is running rather than leaving the screen unchanged.
    Warning::showWarning(tr("UPLOAD"),step,2);
}


const QString FlightsMenu::flightSummary(QString filePath) const{

    QString jsonfile =  filePath.left(filePath.length() - 3);;
    jsonfile.append("json");

    FlightSummaryLog flightsummarylog;
    if (QFileInfo::exists(jsonfile)) {
        return flightSummaryjson(jsonfile);
    } else {
        if (flightsummarylog.flightSummaryigc(filePath, jsonfile)) {
            return flightSummaryjson(jsonfile);
        } else {
            return "N/A \r\n";
        }
    }
}

const QString FlightsMenu::flightSummaryjson(QString jsonfile) const{
    QString ret;

    FlightSummaryLog flightsummarylog;


    FlightSummary flightsummary = flightsummarylog.getFlightSummaryLog(jsonfile);

    if (flightsummary.getStartTime().length() > 10) {
      QDateTime  starttime = QDateTime().fromString(flightsummary.getStartTime());
     // ret = "Date: " + starttime.date().toString("dd-MM-yy") + "\r\n";
      ret = "Start Time: " + starttime.time().toString() + "\r\n";
    } else {
        ret = "Start Time: " + flightsummary.getStartTime() + "\r\n";
    }

    QTime d = flightsummary.getFlightDuraton();
    ret += "Duration: " + d.toString("hh:mm:ss") + "\r\n";
    QString text;
    ret += "Distance: " + text.sprintf("%.02f",(float)flightsummary.getDistance()/1000)  + "Km\r\n";
    ret += "Start Alt: " + QString::number(flightsummary.getStartAltitude())+ "m\r\n";
    ret += "Max Alt: " + QString::number(flightsummary.getMaxAltitude()) + "m\r\n";
    ret += "Max Alt Gain: " + QString::number(flightsummary.getMaxAltitudeGain()) + "m\r\n";
    ret += "Max Climb: " + QString::number(flightsummary.getMaxClimb()/100) + "ms\r\n";
    ret += "Max Sink: " + QString::number(flightsummary.getMaxSink()/100) + "ms\r\n";

    return ret;
}

