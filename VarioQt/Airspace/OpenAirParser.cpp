/*
VarioQt
Copyright (C) 2019  SC TechSwarm SRL

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "OpenAirParser.h"
#include <QRegExp>
#include <QDebug>
#include "xcsoar/Math/Angle.hpp"
#include "UnitsUtils/Distance.h"
#include <cmath>

// ──────────────────────────────────────────────────────────────────────────────
// AirSpacePrimitive / AirSpace boilerplate
// ──────────────────────────────────────────────────────────────────────────────

AirSpacePrimitive::AirSpacePrimitive() : type(POLY), radiusMeters(0) {}

AirSpace::AirSpace() : aClass(AirSpaceClass::UNK) {}

AirSpaceDistanceType AirSpace::getDistance() const { return distance; }
void AirSpace::setDistance(const AirSpaceDistanceType &v) { distance = v; }

void AirSpace::setDrawable(bool draw) { drawable = draw; }
bool AirSpace::isDrawable() const     { return drawable; }

double AirSpace::getALowMeters() const  { return aLowMeters; }
void   AirSpace::setALowMeters(double v){ aLowMeters = v; }
double AirSpace::getAHiMeters() const   { return aHiMeters; }
void   AirSpace::setAHiMeters(double v) { aHiMeters = v; }
double AirSpace::getALowUnits() const   { return aLowUnits; }
void   AirSpace::setALowUnits(double v) { aLowUnits = v; }
double AirSpace::getAHiUnits() const    { return aHiUnits; }
void   AirSpace::setAHiUnits(double v)  { aHiUnits = v; }
AirSpaceHeightType AirSpace::getALowType() const              { return aLowType; }
void               AirSpace::setALowType(const AirSpaceHeightType &v) { aLowType = v; }
AirSpaceHeightType AirSpace::getAHiType() const               { return aHiType; }
void               AirSpace::setAHiType(const AirSpaceHeightType &v)  { aHiType = v; }

// ──────────────────────────────────────────────────────────────────────────────
// Path computation
// ──────────────────────────────────────────────────────────────────────────────

void AirSpace::computePath(Coord center, float px)
{
    path  = QPainterPath();
    inset = QPainterPath();

    for (const AirSpacePrimitive &prim : aPrimitives) {
        if (prim.type == CIRCLE) {
            double dm  = center.distanceSphere(prim.x).toMeters();
            double ang = center.bearingTo(prim.x);
            double dp  = dm * px;
            double rp  = prim.radiusMeters * px;
            path.addEllipse(dp*sin(ang) - rp, dp*cos(ang)*-1 - rp, rp*2, rp*2);
        } else if (prim.type == POLY) {
            QPolygonF poly;
            for (const Coord &c : prim.point) {
                double dm  = center.distanceSphere(c).toMeters();
                double ang = center.bearingTo(c);
                double dp  = dm * px;
                poly.append(QPointF(dp*sin(ang), dp*cos(ang)*-1));
            }
            path.addPolygon(poly);
            path.closeSubpath();
        }
    }
}

// Intersect two infinite lines, each given as a point plus a direction vector.
// Returns false when the lines are (near) parallel.
static bool insetLineIntersect(const QPointF &a, const QPointF &da,
                               const QPointF &b, const QPointF &db, QPointF &out)
{
    qreal cross = da.x() * db.y() - da.y() * db.x();
    if (qAbs(cross) < 1e-9) return false;
    qreal t = ((b.x() - a.x()) * db.y() - (b.y() - a.y()) * db.x()) / cross;
    out = QPointF(a.x() + da.x() * t, a.y() + da.y() * t);
    return true;
}

void AirSpace::computeInset()
{
    inset = QPainterPath();
    const qreal kInsetPx = 5.0;  // hatched band width in screen pixels

    // Build the hatched band as a RING for every subpath: the outer contour is
    // the airspace boundary itself and the inner contour is that boundary offset
    // inward by kInsetPx.  Filled with the (default) odd-even rule this paints a
    // band whose outer edge sits flush on the airspace line and that extends
    // inward -- no gap between the line and the shading.
    //
    // The inward offset shifts each edge perpendicularly inward by kInsetPx and
    // re-intersects consecutive offset edges to yield the new vertices.  This
    // replaces the old "pull every vertex toward the centroid" approximation,
    // which slid vertices along the boundary and left the band visibly offset
    // from the outline for anything but a regular convex polygon.  It uses only
    // polygon math -- no QPainterPathStroker / QPathClipper, which crash on this
    // Qt 5.15 / ARM build for complex paths.
    int n = path.elementCount();
    int i = 0;
    while (i < n) {
        const QPainterPath::Element &e0 = path.elementAt(i);
        if (e0.type != QPainterPath::MoveToElement) { i++; continue; }

        QPolygonF poly;
        poly.append(QPointF(e0.x, e0.y));
        i++;

        bool hasEllipse = false;
        while (i < n && path.elementAt(i).type != QPainterPath::MoveToElement) {
            const QPainterPath::Element &e = path.elementAt(i);
            if (e.type == QPainterPath::CurveToElement) hasEllipse = true;
            poly.append(QPointF(e.x, e.y));
            i++;
        }

        if (hasEllipse) {
            // Circle/ellipse subpath: the band is an annulus between the outline
            // ellipse and a concentric one shrunk by kInsetPx on every side
            // (bounding box of the bezier points is a faithful proxy for the
            // ellipse bounds).
            qreal minX = poly.first().x(), maxX = minX;
            qreal minY = poly.first().y(), maxY = minY;
            for (const QPointF &p : poly) {
                minX = qMin(minX, p.x()); maxX = qMax(maxX, p.x());
                minY = qMin(minY, p.y()); maxY = qMax(maxY, p.y());
            }
            QRectF outer(minX, minY, maxX - minX, maxY - minY);
            QRectF inner(minX + kInsetPx, minY + kInsetPx,
                         (maxX - minX) - 2 * kInsetPx, (maxY - minY) - 2 * kInsetPx);
            inset.addEllipse(outer);
            if (inner.width() > 0 && inner.height() > 0)
                inset.addEllipse(inner);   // odd-even rule leaves this a hole
            continue;
        }

        // closeSubpath() may have appended a duplicate of the first vertex
        while (poly.size() > 1 && poly.last() == poly.first()) poly.removeLast();
        const int m = poly.size();
        if (m < 3) continue;

        // Pick the global inward orientation: the inward edge normal is a fixed
        // 90 degree rotation of the edge direction; a majority vote against the
        // centroid decides which of the two rotations points inward.  This is
        // robust for convex and mildly concave polygons alike.
        qreal cx = 0, cy = 0;
        for (const QPointF &p : poly) { cx += p.x(); cy += p.y(); }
        cx /= m; cy /= m;

        int vote = 0;
        for (int k = 0; k < m; k++) {
            const QPointF a = poly[k], b = poly[(k + 1) % m];
            const QPointF ev = b - a;
            const qreal len = std::sqrt(ev.x() * ev.x() + ev.y() * ev.y());
            if (len < 1e-6) continue;
            const QPointF nrm(ev.y() / len, -ev.x() / len);   // candidate for sign +1
            const QPointF mid((a.x() + b.x()) / 2, (a.y() + b.y()) / 2);
            vote += (nrm.x() * (cx - mid.x()) + nrm.y() * (cy - mid.y()) > 0) ? 1 : -1;
        }
        const qreal sgn = (vote >= 0) ? 1.0 : -1.0;

        // Offset line (point + direction) and inward normal for every edge.
        QVector<QPointF> off(m), dir(m), nrmv(m);
        for (int k = 0; k < m; k++) {
            const QPointF a = poly[k], b = poly[(k + 1) % m];
            const QPointF ev = b - a;
            const qreal len = std::sqrt(ev.x() * ev.x() + ev.y() * ev.y());
            if (len < 1e-6) { off[k] = a; dir[k] = QPointF(1, 0); nrmv[k] = QPointF(0, 0); continue; }
            QPointF nrm(ev.y() / len, -ev.x() / len);
            if (sgn < 0) nrm = QPointF(-nrm.x(), -nrm.y());
            nrmv[k] = nrm;
            off[k] = a + nrm * kInsetPx;
            dir[k] = ev / len;
        }

        // Each new vertex is the intersection of the two offset edges meeting
        // there (a miter).  At a sharp angle the offset edges are nearly parallel
        // and the miter shoots far from the corner, producing a long spike; when
        // it exceeds the miter limit we bevel instead -- emitting the two offset
        // edge ends directly rather than their far-away intersection.
        const qreal kMiterLimit = 2.0;   // max miter length in units of kInsetPx
        QPolygonF shrunk;
        for (int k = 0; k < m; k++) {
            const int prev = (k + m - 1) % m;
            QPointF v;
            if (insetLineIntersect(off[prev], dir[prev], off[k], dir[k], v)) {
                const qreal dx = v.x() - poly[k].x(), dy = v.y() - poly[k].y();
                if (std::sqrt(dx * dx + dy * dy) <= kMiterLimit * kInsetPx) {
                    shrunk.append(v);
                    continue;
                }
            }
            // Parallel or over-long miter: bevel the corner.
            shrunk.append(poly[k] + nrmv[prev] * kInsetPx);
            shrunk.append(poly[k] + nrmv[k] * kInsetPx);
        }
        if (shrunk.size() < 3) continue;
        inset.addPolygon(poly);      // outer contour: the boundary itself
        inset.closeSubpath();
        inset.addPolygon(shrunk);    // inner contour: odd-even rule leaves it a hole
        inset.closeSubpath();
    }
}

// ──────────────────────────────────────────────────────────────────────────────
// OpenAirParser constructor / repath helpers
// ──────────────────────────────────────────────────────────────────────────────

OpenAirParser::OpenAirParser(QStringList filenames)
    : airspaces(filenames)
{
}

bool OpenAirParser::repathRequired(Coord center, float metersToPixels)
{
    if (metersToPixels != pathMetersToPixel)
        return true;
    if (center.distanceSphere(pathCenter).toKiloMeters() > 100)
        return true;
    return false;
}

void OpenAirParser::repathPath(Coord center, float metersToPixels)
{
    pathMetersToPixel = metersToPixels;
    pathCenter        = center;
    for (AirSpace &as : airSpaceUnits)
        if (as.isDrawable())
            as.computePath(pathCenter, pathMetersToPixel);
}

void OpenAirParser::repathInset()
{
    repathInsetBusy.store(true);
    repathInsetStop.store(false);
    for (AirSpace &as : airSpaceUnits) {
        if (repathInsetStop.load())
            break;
        as.computeInset();
    }
    repathInsetBusy.store(false);
}

Coord OpenAirParser::getPathCenter() const { return pathCenter; }

void OpenAirParser::stopRepathInset()
{
    if (repathInsetBusy.load()) {
        repathInsetStop.store(true);
        while (repathInsetBusy.load())
            ;
        repathInsetStop.store(false);
    }
}

// ──────────────────────────────────────────────────────────────────────────────
// Class string conversion
// ──────────────────────────────────────────────────────────────────────────────

QString OpenAirParser::airSpaceClassToString(AirSpaceClass c)
{
    switch (c) {
    case R:   return "R";
    case Q:   return "Q";
    case P:   return "P";
    case A:   return "A";
    case B:   return "B";
    case C:   return "C";
    case D:   return "D";
    case G:   return "G";
    case GP:  return "GP";
    case CTR: return "CTR";
    case W:   return "W";
    case TMZ: return "TMZ";
    case RMZ: return "RMZ";
    default:  return "?";
    }
}

AirSpaceClass OpenAirParser::classFromString(const QString &raw)
{
    // Take only the first whitespace-delimited token and normalise.
    QString s = raw.trimmed().split(' ').first().toUpper();
    if (s == "R")   return R;
    if (s == "Q")   return Q;
    if (s == "P")   return P;
    if (s == "A")   return A;
    if (s == "B")   return B;
    if (s == "C")   return C;
    if (s == "D")   return D;
    if (s == "G")   return G;
    if (s == "GP")  return GP;
    if (s == "CTR") return CTR;
    if (s == "W")   return W;
    if (s == "TMZ") return TMZ;
    if (s == "RMZ") return RMZ;
    // E is a valid ICAO class in some countries
    if (s == "E")   return G;   // treat as uncontrolled
    return UNK;
}

// ──────────────────────────────────────────────────────────────────────────────
// Altitude parsing
// ──────────────────────────────────────────────────────────────────────────────

double OpenAirParser::heightMeters(AirSpaceHeightType type, double units)
{
    switch (type) {
    case GND:   return -10000.0;           // always treated as ground (0m MSL effective)
    case UNLTD: return  100000.0;          // effectively unlimited ceiling
    case MSL:   return  units * Distance::mFromFeet;
    case FL:    return  units * 100.0 * Distance::mFromFeet;
    case STD:   return  units * 100.0 * Distance::mFromFeet;  // pressure altitude, same formula
    default:    return -10000.0;
    }
}

void OpenAirParser::parseAltitude(const QString &inputStr,
                                  AirSpaceHeightType &type,
                                  double &altMeters)
{
    type      = AirSpaceHeightType::NotSet;
    altMeters = 0.0;

    // Normalise: upper-case, collapse whitespace, replace combined-format
    // separators (slash, dash between keywords) with spaces so they tokenise.
    QString line = inputStr.simplified().toUpper();

    // Strip inline comments that survived the main strip
    int commentPos = line.indexOf('*');
    if (commentPos >= 0) line = line.left(commentPos).trimmed();
    commentPos = line.indexOf('#');
    if (commentPos >= 0) line = line.left(commentPos).trimmed();

    // Replace slash and dash with space so "AGL/AMSL" and "AGL-AMSL" both tokenise.
    line.replace('/', ' ');
    line.replace('-', ' ');

    // Tokenise on whitespace
    const QStringList tokens = line.split(' ', Qt::SkipEmptyParts);

    bool inMeters    = false;
    bool numFound    = false;
    double numValue  = 0.0;

    for (const QString &tok : tokens) {
        // ── Unlimited ──
        if (tok.startsWith("UNL") || tok == "UNLIMITED") {
            type = AirSpaceHeightType::UNLTD;
            continue;
        }
        // ── GND variants ──
        if (tok == "GND" || tok == "SFC" || tok == "ASFC" ||
            tok == "AGL" || tok == "GROUND") {
            if (type == AirSpaceHeightType::NotSet)
                type = AirSpaceHeightType::GND;
            continue;
        }
        // ── FL ──
        if (tok == "FL") {
            if (type == AirSpaceHeightType::NotSet)
                type = AirSpaceHeightType::FL;
            continue;
        }
        // ── STD ──
        if (tok == "STD") {
            if (type == AirSpaceHeightType::NotSet)
                type = AirSpaceHeightType::STD;
            continue;
        }
        // ── MSL variants ──
        if (tok == "MSL" || tok == "AMSL" || tok == "ALT") {
            if (type == AirSpaceHeightType::NotSet)
                type = AirSpaceHeightType::MSL;
            continue;
        }
        // ── metres ──
        if (tok == "M" || tok == "METER" || tok == "METERS" ||
            tok == "METRE" || tok == "METRES") {
            inMeters = true;
            continue;
        }
        // ── feet (explicit; also the default for numeric-only entries) ──
        if (tok == "FT" || tok == "F" || tok == "FEET" || tok == "FOOT") {
            inMeters = false;   // explicit feet
            continue;
        }

        // ── Numeric token (may have embedded unit suffix like "1000FT" or "FL095") ──
        // First check for a "FL" prefix attached to a number, e.g. "FL095"
        if (tok.startsWith("FL") && tok.length() > 2) {
            bool ok;
            double v = tok.mid(2).toDouble(&ok);
            if (ok) {
                if (type == AirSpaceHeightType::NotSet)
                    type = AirSpaceHeightType::FL;
                if (!numFound) { numValue = v; numFound = true; }
                continue;
            }
        }

        // Strip trailing unit suffix from numbers like "1000FT", "500M", "1000F"
        QString numStr = tok;
        if (numStr.endsWith("FT") || numStr.endsWith("FEET")) {
            numStr.chop(numStr.endsWith("FT") ? 2 : 4);
            inMeters = false;
        } else if (numStr.endsWith("F") && numStr.length() > 1) {
            numStr.chop(1);
            inMeters = false;
        } else if (numStr.endsWith("M") && numStr.length() > 1) {
            numStr.chop(1);
            inMeters = true;
        }

        bool ok;
        double v = numStr.toDouble(&ok);
        if (ok && !numFound) {
            numValue = v;
            numFound = true;
        }
    }

    // ── Post-process ──
    if (numFound) {
        double valueInFeet = inMeters ? (numValue / Distance::mFromFeet) : numValue;

        if (type == AirSpaceHeightType::NotSet) {
            // No type keyword found; if we have a value, assume feet MSL.
            type = (valueInFeet == 0.0) ? AirSpaceHeightType::GND
                                        : AirSpaceHeightType::MSL;
        }
        altMeters = heightMeters(type, valueInFeet);
    } else {
        // No numeric value found
        if (type == AirSpaceHeightType::NotSet)
            type = AirSpaceHeightType::GND;
        altMeters = heightMeters(type, 0.0);
    }
}

// ──────────────────────────────────────────────────────────────────────────────
// Coordinate parsing
// ──────────────────────────────────────────────────────────────────────────────

bool OpenAirParser::parseCoordinatePart(const QString &rawPart, double &lat, double &lon)
{
    if (rawPart.trimmed().isEmpty()) {
        qWarning("OAP: empty coordinate part at line %d", linenumber);
        return false;
    }

    QString part = rawPart.trimmed();
    QStringList sl = part.split(':');
    QString skyDir;
    double value = 0.0;

    auto extractDir = [](QString &s) -> QString {
        // Remove and return the trailing direction letter (N/S/E/W),
        // tolerating trailing whitespace.
        s = s.trimmed();
        if (s.isEmpty()) return QString();
        QChar last = s.at(s.length() - 1).toUpper();
        if (last == 'N' || last == 'S' || last == 'E' || last == 'W') {
            s.chop(1);
            s = s.trimmed();
            return QString(last);
        }
        return QString();
    };

    if (sl.size() == 1) {
        QString deg = sl.at(0).trimmed();
        skyDir = extractDir(deg);
        if (skyDir.isEmpty()) {
            qWarning() << "OAP: bad sky direction at line" << linenumber << part;
            return false;
        }
        bool ok;
        value = deg.toDouble(&ok);
        if (!ok) {
            qWarning() << "OAP: bad coordinate value at line" << linenumber << part;
            return false;
        }
    } else if (sl.size() == 2) {
        QString deg = sl.at(0).trimmed();
        QString min = sl.at(1).trimmed();
        skyDir = extractDir(min);
        if (skyDir.isEmpty()) {
            qWarning() << "OAP: bad sky direction at line" << linenumber << part;
            return false;
        }
        bool ok1, ok2;
        double d = deg.toDouble(&ok1);
        double m = min.toDouble(&ok2);
        if (!ok1 || !ok2) {
            qWarning() << "OAP: bad coordinate value at line" << linenumber << part;
            return false;
        }
        value = d + m / 60.0;
    } else if (sl.size() == 3) {
        QString deg = sl.at(0).trimmed();
        QString min = sl.at(1).trimmed();
        QString sec = sl.at(2).trimmed();
        skyDir = extractDir(sec);
        if (skyDir.isEmpty()) {
            qWarning() << "OAP: bad sky direction at line" << linenumber << part;
            return false;
        }
        bool ok1, ok2, ok3;
        double d = deg.toDouble(&ok1);
        double m = min.toDouble(&ok2);
        double s = sec.toDouble(&ok3);
        if (!ok1 || !ok2 || !ok3) {
            qWarning() << "OAP: bad coordinate value at line" << linenumber << part;
            return false;
        }
        value = d + m / 60.0 + s / 3600.0;
    } else {
        qWarning("OAP: unexpected coordinate format at line %d", linenumber);
        return false;
    }

    if      (skyDir == "N") { lat =  value; return true; }
    else if (skyDir == "S") { lat = -value; return true; }
    else if (skyDir == "E") { lon =  value; return true; }
    else if (skyDir == "W") { lon = -value; return true; }

    return false;
}

bool OpenAirParser::parseCoordinate(const QString &rawLine, double &lat, double &lon)
{
    lat = 0.0;
    lon = 0.0;

    QString line = rawLine.simplified().toUpper();

    // Find the first N/S/E/W that acts as the boundary between lat and lon.
    QRegExp reg("[NSEW]");
    int pos = reg.indexIn(line, 0);
    if (pos < 0) {
        qWarning() << "OAP: missing sky directions at line" << linenumber;
        return false;
    }

    QString part1 = line.left(pos + 1);
    QString part2 = line.mid(pos + 1);

    bool r1 = parseCoordinatePart(part1, lat, lon);
    bool r2 = parseCoordinatePart(part2, lat, lon);
    return r1 && r2;
}

// ──────────────────────────────────────────────────────────────────────────────
// Arc tessellation (shared by DA and DB)
// ──────────────────────────────────────────────────────────────────────────────

QList<Coord> OpenAirParser::tessellateArc(const Coord &center, double radius_m,
                                           double startRad, double endRad,
                                           int direction)
{
    QList<Coord> pts;

    Angle start = Angle::Radians(startRad);
    Angle end   = Angle::Radians(endRad);

    // Normalise so we always sweep in the correct direction.
    if (direction >= 0) {
        while (end < start) end += Angle::FullCircle();
    } else {
        while (end > start) end -= Angle::FullCircle();
    }

    // Choose step size based on radius to keep polygon smooth but not huge.
    double stepDeg = 1.0;
    if      (radius_m < 1000)  stepDeg = 15.0;
    else if (radius_m < 5000)  stepDeg =  5.0;

    double thresholdDeg = stepDeg * 1.5;
    double stepDir      = (direction >= 0) ? stepDeg : -stepDeg;

    Angle cur = start;
    pts.append([&]{
        Coord c(center);
        c.translateTo(radius_m, cur.Radians());
        return c;
    }());

    while ((end - cur).AbsoluteDegrees() > thresholdDeg) {
        cur += Angle::Degrees(stepDir);
        Coord c(center);
        c.translateTo(radius_m, cur.Radians());
        pts.append(c);
    }

    // Append exact end point.
    Coord endPt(center);
    endPt.translateTo(radius_m, end.Radians());
    pts.append(endPt);

    return pts;
}

// ──────────────────────────────────────────────────────────────────────────────
// Main parse
// ──────────────────────────────────────────────────────────────────────────────

int OpenAirParser::parse()
{
    linenumber = 0;

    for (int fi = 0; fi < airspaces.count(); fi++) {
        QFile f("airspace/" + airspaces.at(fi));
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qWarning() << "OAP: cannot open" << f.fileName();
            continue;
        }

        bool        inAirspace      = false;
        AirSpace    current;
        bool        hasPrimitive    = false;
        AirSpacePrimitive prim;
        Coord       lastVCoord;
        int         lastVDir        = 1;

        auto commitPrimitive = [&]() {
            if (!hasPrimitive) return;
            if (prim.type == POLY && prim.point.size() < 2) {
                // degenerate polygon – discard silently
            } else {
                current.aPrimitives.append(prim);
            }
            prim         = AirSpacePrimitive();
            hasPrimitive = false;
        };

        auto commitAirspace = [&]() {
            if (!inAirspace) return;
            commitPrimitive();
            if (!current.aPrimitives.isEmpty())
                airSpaceUnits.append(current);
            current     = AirSpace();
            inAirspace  = false;
        };

        while (!f.atEnd()) {
            QString raw = f.readLine();
            linenumber++;

            // Remove trailing newline/CR, collapse internal whitespace.
            QString line = raw.simplified();

            // Skip comments and blank lines.
            if (line.isEmpty() || line.startsWith('*') || line.startsWith('#'))
                continue;

            // Strip inline comments.
            int cp = line.indexOf('*');
            if (cp > 0) line = line.left(cp).trimmed();
            cp = line.indexOf('#');
            if (cp > 0) line = line.left(cp).trimmed();
            if (line.isEmpty()) continue;

            // Split into command and data.
            int sp      = line.indexOf(' ');
            QString cmd  = (sp < 0) ? line.toUpper() : line.left(sp).toUpper();
            QString data = (sp < 0) ? QString()       : line.mid(sp + 1).trimmed();

            // ── AC – Airspace Class ──────────────────────────────────────────
            if (cmd == "AC") {
                commitAirspace();
                current.aClass = classFromString(data);
                inAirspace     = true;
                lastVDir       = 1;
                continue;
            }

            // ── AN – Airspace Name ───────────────────────────────────────────
            if (cmd == "AN") {
                if (inAirspace)
                    current.aName = data;
                continue;
            }

            // ── AH – upper altitude ──────────────────────────────────────────
            if (cmd == "AH") {
                if (!inAirspace) continue;
                current.aHiStr = data;
                AirSpaceHeightType ht;
                double hm;
                parseAltitude(data, ht, hm);
                current.setAHiType(ht);
                current.setAHiMeters((hm < 0) ? 10000.0 : hm);
                continue;
            }

            // ── AL – lower altitude ──────────────────────────────────────────
            if (cmd == "AL") {
                if (!inAirspace) continue;
                current.aLowStr = data;
                AirSpaceHeightType lt;
                double lm;
                parseAltitude(data, lt, lm);
                current.setALowType(lt);
                current.setALowMeters(lm);
                continue;
            }

            // ── V – Variable ─────────────────────────────────────────────────
            if (cmd == "V") {
                // normalise: "V X = ..." or "V D = ..."
                QString vdata = data;
                vdata.replace(" =", "=");
                vdata.replace("= ", "=");
                int eq = vdata.indexOf('=');
                if (eq < 0) continue;
                QString var = vdata.left(eq).trimmed().toUpper();
                QString val = vdata.mid(eq + 1).trimmed();

                if (var == "X" || var == "AT") {
                    double lat, lon;
                    if (parseCoordinate(val, lat, lon)) {
                        lastVCoord.setLat(lat);
                        lastVCoord.setLon(lon);
                    }
                } else if (var == "D") {
                    lastVDir = (val.trimmed() == "-") ? -1 : 1;
                }
                // Ignore V W= (width) and others
                continue;
            }

            // ── AT – alternative center point (some files) ───────────────────
            if (cmd == "AT") {
                double lat, lon;
                if (parseCoordinate(data, lat, lon)) {
                    lastVCoord.setLat(lat);
                    lastVCoord.setLon(lon);
                }
                continue;
            }

            // ── DP – Polygon point ───────────────────────────────────────────
            if (cmd == "DP") {
                if (!inAirspace) continue;
                double lat, lon;
                if (!parseCoordinate(data, lat, lon)) {
                    qWarning() << "OAP: bad DP at line" << linenumber;
                    continue;
                }
                if (!hasPrimitive || prim.type != POLY) {
                    commitPrimitive();
                    prim.type    = POLY;
                    hasPrimitive = true;
                }
                Coord c;
                c.setLat(lat);
                c.setLon(lon);
                prim.point.append(c);
                lastVCoord = c;
                continue;
            }

            // ── DC – Circle ──────────────────────────────────────────────────
            if (cmd == "DC") {
                if (!inAirspace) continue;
                commitPrimitive();
                // Some files use a comma as decimal separator (e.g. "1,5").
                QString radiusStr = data.trimmed();
                radiusStr.replace(',', '.');
                bool ok;
                double r = radiusStr.toDouble(&ok);
                if (!ok || r <= 0) {
                    qWarning() << "OAP: bad DC radius at line" << linenumber;
                    continue;
                }
                prim.type         = CIRCLE;
                prim.radiusMeters = r * Distance::mFromNMile;
                prim.x            = lastVCoord;
                hasPrimitive      = true;
                commitPrimitive();   // circles are self-contained; commit immediately
                continue;
            }

            // ── DB – Arc defined by two boundary coordinates ─────────────────
            if (cmd == "DB") {
                if (!inAirspace) continue;
                QStringList args = data.split(',');
                if (args.count() < 2) {
                    qWarning() << "OAP: bad DB (need 2 coords) at line" << linenumber;
                    continue;
                }
                double lat, lon;
                if (!parseCoordinate(args.at(0), lat, lon)) continue;
                Coord startC; startC.setLat(lat); startC.setLon(lon);

                if (!parseCoordinate(args.at(1), lat, lon)) continue;
                Coord endC;   endC.setLat(lat);   endC.setLon(lon);

                double radius_m    = lastVCoord.distanceSphere(startC).toMeters();
                double startBearing = lastVCoord.bearingTo(startC);
                double endBearing   = lastVCoord.bearingTo(endC);

                if (!hasPrimitive || prim.type != POLY) {
                    commitPrimitive();
                    prim.type    = POLY;
                    hasPrimitive = true;
                }

                QList<Coord> arc = tessellateArc(lastVCoord, radius_m,
                                                 startBearing, endBearing, lastVDir);
                for (const Coord &c : arc)
                    prim.point.append(c);

                lastVDir = 1;  // reset after use
                continue;
            }

            // ── DA – Arc defined by radius and angles ────────────────────────
            if (cmd == "DA") {
                if (!inAirspace) continue;
                QStringList args = data.split(',');
                if (args.count() < 3) {
                    qWarning() << "OAP: bad DA (need radius,start,end) at line" << linenumber;
                    continue;
                }
                bool ok1, ok2, ok3;
                double radiusNm   = args.at(0).trimmed().toDouble(&ok1);
                double angleStart = args.at(1).trimmed().toDouble(&ok2);
                double angleEnd   = args.at(2).trimmed().toDouble(&ok3);
                if (!ok1 || !ok2 || !ok3) {
                    qWarning() << "OAP: non-numeric DA values at line" << linenumber;
                    continue;
                }

                double radius_m = radiusNm * Distance::mFromNMile;

                if (!hasPrimitive || prim.type != POLY) {
                    commitPrimitive();
                    prim.type    = POLY;
                    hasPrimitive = true;
                }

                // Convert degrees to radians (DA angles are magnetic/true bearing in degrees).
                double startRad = Angle::Degrees(angleStart).Radians();
                double endRad   = Angle::Degrees(angleEnd).Radians();

                QList<Coord> arc = tessellateArc(lastVCoord, radius_m,
                                                 startRad, endRad, lastVDir);
                for (const Coord &c : arc)
                    prim.point.append(c);

                lastVDir = 1;
                continue;
            }

            // ── Silently ignored commands ────────────────────────────────────
            // SP (stroke/pen), SB (fill/brush), AR (radio freq), TO/TC (text)
            // are styling/metadata – we don't use them.
        }

        // Commit the final airspace in the file.
        commitAirspace();
        f.close();
    }

    pathMetersToPixel = 0;  // force repath on first draw
    return 0;
}
