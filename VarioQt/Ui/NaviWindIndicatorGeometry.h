// Navi windIndicator geometry (NW1). Pure functions shared by the renderer and
// host tests; only the approved 150x150 and 175x175 Navi sizes are defined.
#ifndef NAVI_WIND_INDICATOR_GEOMETRY_H
#define NAVI_WIND_INDICATOR_GEOMETRY_H
#include <QPointF>
#include <QPolygonF>
#include <cmath>
namespace NaviWindIndicatorGeometry {
struct Spec {
    double length;    // L: outline equal sides; pennant tip-to-tail-end length.
    double base;      // L/2 for both variants.
    double tail;      // Pennant only: outward extent beyond the circumference.
    double tailWidth; // Pennant only.
    int numberGap;    // Clearance between indicator tip and wind-speed numeral.
};
inline Spec spec(int side) { return side==175 ? Spec{17.,8.5,4.,3.,2} : Spec{15.,7.5,4.,3.,2}; }
// Height of the outline isosceles triangle: legs L, base L/2.
inline double outlineHeight(const Spec &s) { return std::sqrt(s.length*s.length-s.base*s.base/4.); }
// direction: unit vector from the circle center toward the wind-from point.
inline QPointF perpendicular(const QPointF &d) { return QPointF(-d.y(),d.x()); }
// Hollow isosceles triangle: base centered on the circumference, tip radially inward.
inline QPolygonF outline(const QPointF &center,double radius,const QPointF &d,const Spec &s)
{
    const QPointF t=perpendicular(d),mid=center+d*radius;
    QPolygonF p; p<<center+d*(radius-outlineHeight(s))<<mid+t*(s.base/2)<<mid-t*(s.base/2);
    return p;
}
// Solid inward triangle (base L/2 on the circumference) plus a short outward tail;
// tip-to-tail-end length is L.
inline QPolygonF pennantTriangle(const QPointF &center,double radius,const QPointF &d,const Spec &s)
{
    const QPointF t=perpendicular(d),mid=center+d*radius;
    QPolygonF p; p<<center+d*(radius-(s.length-s.tail))<<mid+t*(s.base/2)<<mid-t*(s.base/2);
    return p;
}
inline QPolygonF pennantTail(const QPointF &center,double radius,const QPointF &d,const Spec &s)
{
    const QPointF t=perpendicular(d),inner=center+d*radius,outer=center+d*(radius+s.tail);
    const double h=s.tailWidth/2;
    QPolygonF p; p<<inner+t*h<<outer+t*h<<outer-t*h<<inner-t*h;
    return p;
}
inline QPointF tip(const QPointF &center,double radius,const QPointF &d,const Spec &s,bool pennant)
{ return center+d*(radius-(pennant ? s.length-s.tail : outlineHeight(s))); }
// Center of a horizontal w x h numeral box placed just inside the tip, on the same ray.
inline QPointF numberCenter(const QPointF &tipPoint,const QPointF &d,const Spec &s,int w,int h)
{
    const double extent=std::abs(d.x())*w/2.+std::abs(d.y())*h/2.;
    return tipPoint-d*(s.numberGap+extent);
}
}
#endif
