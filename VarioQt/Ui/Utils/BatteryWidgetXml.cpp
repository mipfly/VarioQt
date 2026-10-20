// SPDX-License-Identifier: GPL-3.0-or-later
#include "BatteryWidgetXml.h"
#include <QXmlStreamReader>
#include <QStringList>
#include <QVector>
namespace BatteryWidgetXml {
bool isBatteryType(const QString &type)
{
    return type == QLatin1String("BatteryGraphic") || type == QLatin1String("BatteryPercent");
}
namespace {
bool decimal(const QString &text, quint64 &number)
{
    if (text.isEmpty()) return false;
    for (QChar c : text) if (c < QLatin1Char('0') || c > QLatin1Char('9')) return false;
    bool ok = false;
    number = text.toULongLong(&ok, 10);
    return ok;
}
bool geometry(const QXmlStreamAttributes &a, const QString &type, bool landscape, QRect &rect)
{
    const int width = type == QLatin1String("BatteryGraphic") ? 28 : 24;
    const int pageWidth = landscape ? 400 : 300, pageHeight = landscape ? 300 : 400;
    const QStringList allowed{QStringLiteral("type"), QStringLiteral("x"), QStringLiteral("y"),
        QStringLiteral("width"), QStringLiteral("height")};
    for (const auto &attribute : a)
        if (!attribute.namespaceUri().isEmpty() || attribute.qualifiedName() != attribute.name()
                || !allowed.contains(attribute.name().toString())) return false;
    quint64 x = 0, y = 0, w = 0, h = 0;
    if (a.hasAttribute("x") && !decimal(a.value("x").toString(), x)) return false;
    if (a.hasAttribute("y") && !decimal(a.value("y").toString(), y)) return false;
    if (a.hasAttribute("width") != a.hasAttribute("height")) return false;
    if (a.hasAttribute("width") && (!decimal(a.value("width").toString(), w)
            || !decimal(a.value("height").toString(), h) || w != quint64(width) || h != 12)) return false;
    if (x > quint64(pageWidth - width) || y > quint64(pageHeight - 12)) return false;
    rect = QRect(int(x), int(y), width, 12);
    return true;
}
struct Candidate { qint64 offset; int depth; Admission admission; bool valid; };
}
Document inspect(const QByteArray &bytes, int selectedPage, bool activeLandscape)
{
    Document result;
    QXmlStreamReader xml(bytes);
    QStringList stack;
    QVector<Candidate> candidates;
    int page = 0;
    bool landscape = false;
    // Device interpretation deliberately matches scanHead(), including missing => portrait.
    bool readingDevice = false;
    QString device;
    while (!xml.atEnd()) {
        const auto token = xml.readNext();
        if (token == QXmlStreamReader::DTD) result.prohibitedDtd = true;
        if (token == QXmlStreamReader::StartElement) {
            for (auto &c : candidates) c.valid = false; // battery elements must be leaves
            const auto attrs = xml.attributes();
            const QString name = xml.name().toString();
            if (name == QLatin1String("page")) ++page; // same numbering as production stream
            if (name == QLatin1String("device")) { readingDevice = true; device.clear(); }
            const QString type = attrs.value("type").toString();
            if (isBatteryType(type)) {
                Candidate c{xml.characterOffset(), stack.size() + 1, {type, {}}, false};
                c.valid = name == QLatin1String("ui") && xml.namespaceUri().isEmpty()
                        && xml.qualifiedName() == xml.name()
                        && stack == QStringList{QStringLiteral("uiitems"), QStringLiteral("page")}
                        && page == selectedPage && geometry(attrs, type, activeLandscape, c.admission.geometry);
                candidates.append(c);
            }
            // Expanded local names alone cannot authorize a namespaced ancestor.
            stack.append(xml.namespaceUri().isEmpty() && xml.qualifiedName() == xml.name()
                         ? name : QStringLiteral("#namespaced"));
        } else if (token == QXmlStreamReader::ProcessingInstruction) {
            for (auto &c : candidates) c.valid = false;
        } else if (token == QXmlStreamReader::Characters || token == QXmlStreamReader::EntityReference) {
            if (readingDevice) device += xml.text();
            if (!xml.isWhitespace()) for (auto &c : candidates) c.valid = false;
        } else if (token == QXmlStreamReader::EndElement) {
            if (xml.name() == QLatin1String("device") && readingDevice) {
                landscape = device == QLatin1String("400x300"); readingDevice = false;
            }
            while (!candidates.isEmpty() && candidates.last().depth == stack.size()) {
                const Candidate c = candidates.takeLast();
                if (c.valid) result.nodes.insert(c.offset, c.admission);
            }
            if (!stack.isEmpty()) stack.removeLast();
        }
    }
    result.wellFormed = !xml.hasError();
    result.headerMatches = landscape == activeLandscape;
    if (!result.wellFormed || !result.headerMatches || result.prohibitedDtd) result.nodes.clear();
    return result;
}
}
