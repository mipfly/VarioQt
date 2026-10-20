// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef BATTERY_WIDGET_XML_H
#define BATTERY_WIDGET_XML_H
#include <QByteArray>
#include <QHash>
#include <QRect>
#include <QString>
namespace BatteryWidgetXml {
struct Admission { QString type; QRect geometry; };
struct Document {
    QHash<qint64, Admission> nodes; // original StartElement characterOffset, never filtered ordinal
    bool wellFormed = false;
    bool headerMatches = false;
    bool prohibitedDtd = false;
};
bool isBatteryType(const QString &type);
Document inspect(const QByteArray &bytes, int selectedPage, bool activeLandscape);
}
#endif
