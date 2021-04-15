#include "FlightsMenu.h"

#include "Ui/ChooseInput.h"
#include "Ui/Warning.h"
#include "Utils/FileUtils.h"
#include "Connectivity/AccountConnectionManager.h"
#include "Ui/GlideDetails.h"

FlightsMenu::FlightsMenu(MenuListModel *parentMenu, QObject *parent) : MenuListModel(parentMenu, parent) , mFlights("flights")
{
    mFlightNameList = mFlights.files(false);
     mFlightNameListWithExtension = mFlights.files(true);
    connect(&mIgcUploader,SIGNAL(message(QString,QString)),this,SLOT(messageReceived(QString,QString)));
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
    Q_UNUSED ( index )
    return QString();
}

void FlightsMenu::messageReceived(QString msg, QString capt)
{
    Warning::showWarning(capt,msg,3);
}
