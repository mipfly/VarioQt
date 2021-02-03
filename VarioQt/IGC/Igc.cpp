#include "Igc.h"

#include <QDate>
#include <QDebug>

#include "IgcHeader.h"
#include "Application/Version.h"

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
    mIgcFileNames = mIgcFiles.files(true);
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
        name = nameBase + QString::number(i)+".IGC";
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

QString Igc::createNewFile(float hdop)
{
    QString igcFileName = nameNext();
    mIgcFileHandler.setFileName("flights/"+igcFileName);
    if(!mIgcFileHandler.open(QIODevice::WriteOnly))
    {
        qDebug()<<"Error creating new IGC file!";
        return "";
    }
    int prec = hdop * 1.5;
    if(prec>999)prec=999;

    QTextStream out(&mIgcFileHandler);
    out << "A" << "XMI" << "000," << IgcHeader::flightRecorder() << "\r\n";
    out << "HFDTE" << QDate::currentDate().toString("ddMMyy") << "\r\n";
    out << "HFFXA" << QString::number(prec).rightJustified(3,'0') << "\r\n";
    out << "HFPLTPILOTINCHARGE: " << IgcHeader::pilotName() << "\r\n";
    out << "HFCM2CREW2:NIL" << "\r\n";
    out << "HFGTYGLIDERTYPE:" << IgcHeader::glider() << "\r\n";
    out << "HFGIDGLIDERID:" << IgcHeader::gliderId() << "\r\n";
    out << "HFDTM100GPSDATUM:WGS84" << "\r\n";
    out << "HFRFWFIRMWAREVERSION:" << Version::getFirmwareVersion() << "\r\n";
    out << "HFRHWHARDWAREVERSION:NIL" << "\r\n";
    out << "HFCIDCOMPETITIONID: " << IgcHeader::competitionId() << "\r\n";
    out << "HFCCLCOMPETITIONCLASS: " << IgcHeader::competitionClass() << "\r\n";
    out << "HFFTYFRTYPE: " << IgcHeader::manufacturer() << ',' << IgcHeader::flightRecorder() << "\r\n";
    out << "HFGPS:" << IgcHeader::gpsReceiverManufacturer() << ',' << IgcHeader::gpsReceiverModel()
        << ',' << IgcHeader::gpsReceiverMaxAltitude() << ',' << IgcHeader::gpsReceiverMaxAltitude() << "m\r\n";
    out << "HFPRSPRESSALTSENSOR: " << IgcHeader::pressureSensorManufacturer() << ',' << IgcHeader::pressureSensorModel() << ','
        << IgcHeader::pressureSensorAltitude() << "m\r\n";
    out << "HFALGALTGPS:GEO\r\n";
    out << "HFALPALTPRESSURE:ISA\r\n";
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
