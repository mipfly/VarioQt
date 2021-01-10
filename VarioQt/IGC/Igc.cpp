#include "Igc.h"

#include <QDate>
#include <QDebug>

#include "IgcHeader.h"

void Igc::setUseStdandardIgcName(bool useStdandardIgcName)
{
    mUseStdandardIgcName = useStdandardIgcName;
}

void Igc::setLocationName(const QString &locationName)
{
    mLocationName = locationName;
}

Igc::Igc() : mIgcFiles("flights")
{
    mIgcFileNames = mIgcFiles.files(false);
}

QString Igc::nameNext()
{
    QString nameBase;
    nameBase+=QDate::currentDate().toString("yyyy-MM-dd");
    nameBase+="-";

    if(mUseStdandardIgcName)
    {
        nameBase+=IgcHeader::pilotName();
    }
    else
    {
        nameBase+=mLocationName;
    }
    nameBase+="-";
    QString name;
    for(int i=1;i<=100;i++)
    {
        name = nameBase + QString::number(i);
        if(mIgcFileNames.contains(name))
        {
            continue;
        }
        else
        {
            break;
        }
    }
    return name;
}

QString Igc::createNewFile()
{
    QString igcFileName = nameNext();
    mIgcFileHandler.setFileName("flights/"+igcFileName);
    if(!mIgcFileHandler.open(QIODevice::WriteOnly))
    {
        qDebug()<<"Error creating new IGC file!";
        return "";
    }
    QTextStream out(&mIgcFileHandler);
    out << "A" << "XMI" << "000," << IgcHeader::flightRecorder() << "\r\n";
    out << "HFDTE" << QDate::currentDate().toString("dd-MM-yy") << "\r\n";
    out << "HFPLTPILOT: " << IgcHeader::pilotName() << "\r\n";
    out << "HFGTYGLIDERTYPE:" << IgcHeader::glider() << "\r\n";
    out << "HFGIDGLIDERID:" << IgcHeader::gliderId() << "\r\n";
    out << "HFDTM100GPSDATUM:WGS-1984" << "\r\n";
    //out << "HFRFWFIRMWAREVERSION: " << header.firmware << "\r\n";
    //out << "HFRHWHARDWAREVERSION: " << header.hardware << "\r\n";
    out << "HFFTYFRTYPE: " << IgcHeader::manufacturer() << ',' << IgcHeader::flightRecorder() << "\r\n";
    out << "HFGPS:" << IgcHeader::gpsReceiverManufacturer() << ',' << IgcHeader::gpsReceiverModel()
        << ',' << IgcHeader::gpsReceiverMaxAltitude() << ',' << IgcHeader::gpsReceiverMaxAltitude() << "m\r\n";
    out << "HFPRSPRESSALTSENSOR: " << IgcHeader::pressureSensorManufacturer() << ',' << IgcHeader::pressureSensorModel() << ','
        << IgcHeader::pressureSensorAltitude() << "m\r\n";

    /*
    if (!header.competitionId.empty()) {
        out << "HFCIDCOMPETITIONID: " << header.competitionId << "\r\n";
    }

    if (!header.competitionClass.empty()) {
        out << "HFCCLCOMPETITIONCLASS: " << header.competitionClass << "\r\n";
    }
    */
    out << "I023638FXA3941SIU\r\n";

    return igcFileName;
}

void Igc::closeFile()
{
    mIgcFileHandler.close();
}

void Igc::writeLine(QString line)
{
    QTextStream out(&mIgcFileHandler);
    out<<line;
}
