#include "FlightsMenu.h"

#include "Ui/ChooseInput.h"
#include "Ui/Warning.h"
#include "Utils/FileUtils.h"
#include "Connectivity/AccountConnectionManager.h"
#include "Ui/GlideDetails.h"
#include "Utils/FlightSummary.h"
#include "Utils/FlightSummaryLog.h"

FlightsMenu::FlightsMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent) , mFlights("flights")
{
    mFlightNameList = mFlights.files(false);
     mFlightNameListWithExtension = mFlights.files(true);
    connect(&mIgcUploader,SIGNAL(message(QString,QString)),this,SLOT(messageReceived(QString,QString)));
    connect(&mIgcUploader,SIGNAL(progress(QString)),this,SLOT(progressReceived(QString)));
}

int FlightsMenu::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED ( parent )
    return mFlightNameList.count() + 1;
}

const QString FlightsMenu::captionForIndex(int index) const
{
    if(index>=mFlightNameList.count())return QString(tr("Back"));
    else return mFlightNameList.at(index);
}

MenuListModel::MenuType FlightsMenu::typeForIndex(int index) const
{
    if(index>=mFlightNameList.count())return Back;
    else return Choice;
}

void FlightsMenu::before(MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
}

void FlightsMenu::execAtIndex(int index, MenuDialog &menuDialog)
{
    Q_UNUSED ( menuDialog )
    ChooseInput *ci = new ChooseInput;
    ci->setCaption(tr("Flight"));
    ci->setValue(tr("Action?"));
    ci->setChouse1(tr("Upload"));
    ci->setChouse2(tr("Delete"));
    ci->setChouse3(tr("Show"));

    ci->exec();

    int selected = ci->choice();
    delete ci;

    if(selected == 3)
    {
        GlideDetails glideDetailsUi;
        glideDetailsUi.setIgcPath("flights/" + mFlightNameListWithExtension.at(index));
        glideDetailsUi.move(0,0);
        glideDetailsUi.setFocus();
        glideDetailsUi.exec();
    }

    if(selected == 2)
    {

        ChooseInput *ci = new ChooseInput;
        ci->setCaption(tr("Delete"));
        ci->setValue(tr("Confirm?"));
        ci->setChouse1(tr("Cancel"));
        ci->setChouse3(tr("Ok"));

        ci->exec();

        int selectedConfirm = ci->choice();
        delete ci;

        if(selectedConfirm == 3)
        {
            FileUtils::remove("flights/"+mFlightNameListWithExtension.at(index));
            mFlightNameList.removeAt(index);
            mFlightNameListWithExtension.removeAt(index);
            dataChanged(QModelIndex(), QModelIndex());
        }
        else
        {

        }
    }

    if(selected == 1)
    {
        ChooseInput *ci = new ChooseInput;
        ci->setCaption(tr("Upload"));
        ci->setValue(tr("Target?"));
        ci->setChouse1(tr("Cloud"));
        ci->setChouse2(tr("XCCont."));
        ci->setChouse3(tr("Cancel"));

        ci->exec();

        int selectedConfirm = ci->choice();
        delete ci;

        bool fwToXcContest = false;
        if(selectedConfirm == 3)return;
        if(selectedConfirm == 2)fwToXcContest = true;

        //begin upload procedure
        AccountConnectionManager acm;
        mIgcUploader.setUserId(acm.accountId());
        mIgcUploader.setUserKey(acm.accountKey());
        mIgcUploader.setFilename("flights/" + mFlightNameListWithExtension.at(index));
        mIgcUploader.upload(fwToXcContest);

        dataChanged(QModelIndex(), QModelIndex());
    }
}

MenuListModel *FlightsMenu::modelForIndex(int index)
{
    Q_UNUSED ( index )
    return nullptr;
}

const QString FlightsMenu::descAtIndex(int index) const
{
    if(index<mFlightNameList.count()) {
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

