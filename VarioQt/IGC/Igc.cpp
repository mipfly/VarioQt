#include "Avionics/FlightDataSession.h"
#include "Igc.h"

#include <QDate>
#include <QDebug>
#include <QFileInfo>
#include <QTextStream>

#include "IgcHeader.h"
#include "Application/Version.h"

void Igc::setUseStdandardIgcName(bool useStdandardIgcName)
{
    mUseStdandardIgcName = useStdandardIgcName;
}

void Igc::setLocationName(const QString &locationName)
{
    QString safeName;
    for (QChar ch : locationName) {
        switch (ch.unicode()) {
        case 0x0103: case 0x00E2: ch = QChar('a'); break; // ă, â
        case 0x0102: case 0x00C2: ch = QChar('A'); break; // Ă, Â
        case 0x00EE: ch = QChar('i'); break; // î
        case 0x00CE: ch = QChar('I'); break; // Î
        case 0x0219: case 0x015F: ch = QChar('s'); break; // ș, ş
        case 0x0218: case 0x015E: ch = QChar('S'); break; // Ș, Ş
        case 0x021B: case 0x0163: ch = QChar('t'); break; // ț, ţ
        case 0x021A: case 0x0162: ch = QChar('T'); break; // Ț, Ţ
        default: break;
        }
        const ushort c = ch.unicode();
        const bool allowed = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')
                || (c >= '0' && c <= '9') || c == '-' || c == '_';
        const QChar replacement = allowed ? ch : QChar('_');
        if (replacement != '_' || !safeName.endsWith('_'))
            safeName += replacement;
    }
    while (safeName.startsWith('-') || safeName.startsWith('_'))
        safeName.remove(0, 1);
    while (safeName.endsWith('-') || safeName.endsWith('_'))
        safeName.chop(1);
    mLocationName = safeName.isEmpty() ? QStringLiteral("NO-LOCATION") : safeName;
}

Igc::Igc()
{
}

QString Igc::nameNext()
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return QString();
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
    for(int i=1;i<=100;i++)
    {
        const QString base = "flights/" + nameBase + QString::number(i);
        if (!QFileInfo::exists(base + ".IGC") && !QFileInfo::exists(base + ".json"))
            return nameBase + QString::number(i) + ".IGC";
    }
    return QString();
}

QString Igc::createNewFile(float hdop)
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return QString();
    QString igcFileName = nameNext();
    if (igcFileName.isEmpty()) {
        qWarning() << "No free IGC filename in the 1..100 range";
        return QString();
    }
    mIgcFileHandler.setFileName("flights/"+igcFileName);
    // Reserve the candidate exclusively, including against a concurrent creator.
    if(!mIgcFileHandler.open(QIODevice::WriteOnly | QIODevice::NewOnly))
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

    out.flush();
    if (out.status() != QTextStream::Ok || !mIgcFileHandler.flush()) {
        qWarning() << "Error writing new IGC header";
        mIgcFileHandler.close();
        mIgcFileHandler.remove(); // Only the file exclusively created above.
        return QString();
    }
    return igcFileName;
}

void Igc::closeFile()
{
    mIgcFileHandler.close();
}

void Igc::writeLine(QString line)
{
    if (!FlightDataSession::instance().allowsFlightSideEffects()) return;
    QTextStream out(&mIgcFileHandler);
    out<<line;
}
