#include "Navi.h"
#include "NaviCenterSymbolGeometry.h"
#include "NaviWindIndicatorGeometry.h"
#include "Utils/BoxColourScheme.h"
#include "Utils/BoxTypographyFonts.h"
#include "Utils/UiElementDescriptor.h"
#include "UnitsUtils/UnitConverter.h"
#include <limits>
#include <QMap>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QRawFont>
#include <QResizeEvent>
#include <QtMath>
#include <cmath>
#include <functional>
#include <stdexcept>

namespace {
struct Configuration { int side; double center, radius, symbolUnit; int small, north; };
Configuration configuration(Navi::FixedSize size)
{
    switch (size) {
    case Navi::FixedSize::Px150: return {150, 74.5, 66., 66./41., 13, 18};
    case Navi::FixedSize::Px175: return {175, 87., 77., 77./41., 15, 20};
    }
    throw std::invalid_argument("Navi supports only FixedSize::Px150 and Px175");
}
double norm(double a) { return a - 360*std::floor(a/360); }
QPointF ray(double degrees) { double a=degrees*M_PI/180; return {std::sin(a),-std::cos(a)}; }
bool ink(const QImage &im, int x, int y) { return im.pixel(x,y)==qRgb(0,0,0); }
QImage blank(int size) { QImage im(size,size,QImage::Format_RGB32); im.fill(Qt::white); return im; }
QRect bounds(const QImage &im)
{
    QRect box;
    for (int y=0;y<im.height();++y) for (int x=0;x<im.width();++x)
        if (ink(im,x,y)) box=box.united(QRect(x,y,1,1));
    return box;
}
struct Sprite { QImage image; };
struct Layer { QString name; QImage im; QVector<QPoint> points; };
Layer makeLayer(const QString &name, const QImage &im)
{
    QVector<QPoint> points; const QRect box=bounds(im);
    for (int y=box.top();y<=box.bottom();++y) for (int x=box.left();x<=box.right();++x)
        if (ink(im,x,y)) points<<QPoint(x,y);
    return {name,im,points};
}
int distanceSquared(const Layer &a, const Layer &b)
{
    int best=1000000;
    for (QPoint x:a.points) for (QPoint y:b.points) {
        QPoint delta=x-y; best=qMin(best,delta.x()*delta.x()+delta.y()*delta.y());
    }
    return best;
}
bool drawableAngle(double value) { return std::isfinite(value) && std::isfinite(value*M_PI); }
bool sameNumber(double a, double b) { return a==b || (std::isnan(a) && std::isnan(b)); }
bool sameSnapshot(const Navi::Snapshot &a, const Navi::Snapshot &b)
{
    return sameNumber(a.track,b.track) && a.trackValid==b.trackValid
        && sameNumber(a.rawWaypoint,b.rawWaypoint) && a.rawWaypointValid==b.rawWaypointValid
        && sameNumber(a.optimizedWaypoint,b.optimizedWaypoint) && a.optimizedWaypointValid==b.optimizedWaypointValid
        && a.optimizedTarget==b.optimizedTarget
        && sameNumber(a.lastLift,b.lastLift) && a.lastLiftValid==b.lastLiftValid
        && sameNumber(a.windFrom,b.windFrom) && a.windFromValid==b.windFromValid
        && sameNumber(a.windSpeedMps,b.windSpeedMps) && a.windSpeedValid==b.windSpeedValid
        && a.sourceGeneration==b.sourceGeneration;
}
}

struct Navi::Private {
    FixedSize size;
    Snapshot input;
    QString centerSymbol=QStringLiteral("current");
    QString windIndicator; // Empty: attribute absent, original wind arrow.
    bool showSpeed=false, aligned=false, unitFallback=false;
    WindSpeedUnit speedUnit=WindSpeedUnit::Kmh;
    UiElementDescriptor::BoxColour waypointColor = UiElementDescriptor::BoxColour::Unset;
    UiElementDescriptor::BoxColour optimizedColor = UiElementDescriptor::BoxColour::Unset;
    UiElementDescriptor::BoxColour thermalColor = UiElementDescriptor::BoxColour::Unset;
    UiElementDescriptor::BoxColour windColor = UiElementDescriptor::BoxColour::Unset;
    UiElementDescriptor::BoxColour gliderColor = UiElementDescriptor::BoxColour::Unset;
    DisplayPanelType colourPanel = DisplayPanelType::Mono;
    UiColorMode colorMode = UiColorMode::Legacy;
    QString target;
    std::array<bool,4> hidden{{false,false,false,false}};
    QRawFont face;
    // Per-instance and bounded: old dynamic numeral sprites cannot grow forever.
    static const int cacheLimit=32;
    QMap<QString,Sprite> sprites;
    QImage frame;
    Diagnostics diagnostic;
    unsigned textWarnings=0;
    struct Frame { QVector<Layer> layers,candidates; QImage fullCircle,composite; };

    explicit Private(FixedSize fixed):size(fixed)
    {
        const auto &resolved=BoxTypographyFonts::resolve(UiElementDescriptor::NumericFont::RobotoCondensedBold);
        if (!resolved.useLegacy()) face=resolved.rawFont;
        diagnostic.fontAvailable=face.isValid();
        if (!diagnostic.fontAvailable)
            qWarning("Navi: bundled font load failed (BoxTypographyFonts reason=%d); text omitted, navigation geometry retained; no substitute used",
                     int(resolved.failure));
    }
    bool trackValid() const { return input.trackValid && drawableAngle(input.track); }
    bool rawValid() const { return trackValid() && input.rawWaypointValid && drawableAngle(input.rawWaypoint-input.track); }
    bool optimizedValid() const
    {
        return rawValid() && input.optimizedWaypointValid && drawableAngle(input.optimizedWaypoint-input.track)
            && !input.optimizedTarget.isEmpty();
    }
    bool windValid() const { return trackValid() && input.windFromValid && drawableAngle(input.windFrom-input.track); }
    QRgb layerColor(const QString &name) const
    {
        auto resolve = [this](UiElementDescriptor::BoxColour c) {
            return BoxColours::resolveIndicatorColor(c, colourPanel, colorMode).rgb();
        };
        if (name == QLatin1String("aircraft")) return resolve(gliderColor);
        if (name == QLatin1String("raw-waypoint")) return resolve(waypointColor);
        if (name == QLatin1String("optimized-waypoint")) return resolve(optimizedColor);
        if (name == QLatin1String("last-lift-enclosure") || name == QLatin1String("last-lift-glyph"))
            return resolve(thermalColor);
        if (name == QLatin1String("wind-arrow")) return resolve(windColor);
        return qRgb(0, 0, 0);
    }
    void clearHistory() { aligned=false; target.clear(); hidden.fill(false); }
    void updateAlignment()
    {
        if (!optimizedValid()) { aligned=false; target.clear(); return; }
        if (target!=input.optimizedTarget) { aligned=false; target=input.optimizedTarget; }
        const double difference=std::abs(std::remainder(input.optimizedWaypoint-input.track,360.));
        if (difference<=5.) aligned=true;
        else if (difference>=7.) aligned=false;
    }
    Sprite textFailure(unsigned flag, const char *reason)
    {
        if (!(textWarnings & flag)) {
            textWarnings |= flag;
            qWarning("Navi: text rendering failed (%s); affected text omitted, navigation geometry retained", reason);
        }
        return {};
    }
    Sprite text(const QString &value, int targetHeight)
    {
        if (!face.isValid()) return {};
        const QString key=value+"/"+QString::number(targetHeight);
        auto cached=sprites.constFind(key);
        if (cached!=sprites.constEnd()) return cached.value();
        QRawFont font=face; font.setPixelSize(targetHeight?37:8);
        for (QChar ch:value) if (!font.supportsCharacter(ch)) return textFailure(1,"missing glyph");
        const auto glyphs=font.glyphIndexesForString(value);
        const auto advances=font.advancesForGlyphIndexes(glyphs);
        QPainterPath path; double x=0;
        for (int i=0;i<glyphs.size();++i) {
            path.addPath(QTransform::fromTranslate(x,0).map(font.pathForGlyph(glyphs[i])));
            x+=advances[i].x();
        }
        const QRectF rawBounds=path.boundingRect();
        if (rawBounds.isEmpty()) return textFailure(2,"empty glyph outline");
        const double scale=targetHeight?targetHeight/rawBounds.height():1;
        path=QTransform::fromScale(scale,scale).map(path); const QRectF b=path.boundingRect();
        QImage scratch(qCeil(b.width())+12,qCeil(b.height())+12,QImage::Format_RGB32); scratch.fill(Qt::white);
        if (scratch.isNull()) return textFailure(4,"glyph image allocation");
        { QPainter p(&scratch); p.setRenderHint(QPainter::Antialiasing,false);
          if (!p.isActive()) return textFailure(8,"glyph painter initialization");
          p.translate(6-b.left(),6-b.top()); p.fillPath(path,Qt::black); }
        const QRect actual=bounds(scratch);
        if (actual.isEmpty()) return textFailure(16,"empty glyph raster");
        Sprite result{scratch.copy(actual)};
        if (sprites.size()>=cacheLimit) sprites.erase(sprites.begin());
        sprites.insert(key,result); return result;
    }
    // Shared W SPD numeral: unavailable input yields a null sprite.
    Sprite windSpeedNumber(int numberH, int maxWidth)
    {
        if (!(input.windSpeedValid && std::isfinite(input.windSpeedMps) && input.windSpeedMps>=0)) return {};
        // Keep G6's double km/h expression exactly. Other units use
        // production conversion APIs, whose native contract is float.
        double value=input.windSpeedMps*3.6;
        if (speedUnit!=WindSpeedUnit::Kmh) {
            if (input.windSpeedMps>std::numeric_limits<float>::max())
                value=std::numeric_limits<double>::infinity();
            else if (speedUnit==WindSpeedUnit::Knots)
                value=UnitConverter::metersPerSecondToKnots(static_cast<float>(input.windSpeedMps));
            else value=UnitConverter::metersPerSecondToMilesPerHour(static_cast<float>(input.windSpeedMps));
        }
        diagnostic.windSpeedNotRepresentable=!std::isfinite(value);
        QString formatted=std::isfinite(value) ? QString::number(value,'f',0) : QString();
        diagnostic.windSpeedOutsideValidatedEnvelope=formatted.isEmpty() || formatted.size()>3;
        if (diagnostic.windSpeedOutsideValidatedEnvelope) formatted="HI";
        Sprite number=text(formatted,numberH);
        if (number.image.width()>maxWidth || number.image.height()>numberH) {
            diagnostic.windSpeedOutsideValidatedEnvelope=true;
            formatted="HI"; number=text(formatted,numberH);
        }
        if (!number.image.isNull()) diagnostic.windSpeedText=formatted;
        return number;
    }
    Frame draw(int margin, bool advanceSuppression)
    {
        const auto config=configuration(size); const int side=config.side;
        Frame result; result.composite=blank(side+2*margin);
        const double radius=config.radius,k=config.symbolUnit;
        const QPointF center(config.center,config.center);
        auto paint=[&](const QString &name,const std::function<void(QPainter&)> &drawLayer) {
            QImage im=blank(side+2*margin);
            { QPainter p(&im); p.translate(margin,margin);
              p.setRenderHint(QPainter::Antialiasing,false); p.setRenderHint(QPainter::TextAntialiasing,false);
              p.setPen(QPen(Qt::black,1)); p.setBrush(Qt::NoBrush); drawLayer(p); }
            return makeLayer(name,im);
        };
        auto add=[&](const QString &name,const std::function<void(QPainter&)> &drawLayer) {
            result.layers<<paint(name,drawLayer);
        };
        {
            // North-up is a visual baseline, never a qualified TRACK sample.
            const double visualTrack=trackValid()?input.track:0.;
            for (int i=0;i<4;++i) {
                QString letter=QString("NESW").mid(i,1); Sprite sp=text(letter,i==0?config.north:config.small);
                QPointF pos=center+ray(i*90-visualTrack)*radius;
                int x=qRound(pos.x()-(sp.image.width()-1)/2.),y=qRound(pos.y()-(sp.image.height()-1)/2.);
                result.candidates<<paint("cardinal-"+letter,[=](QPainter &p){
                    if (!sp.image.isNull()) p.drawImage(x,y,sp.image);
                });
            }
            QPointF d=ray(norm(windValid()?input.windFrom-input.track:0.)),t(-d.y(),d.x());
            QPointF tip=center+d*(radius-5*k),base=center+d*(radius+k);
            QPolygonF triangle; triangle<<tip<<base+t*4*k<<base-t*4*k;
            const auto windSpec=NaviWindIndicatorGeometry::spec(side);
            Layer wind=paint("wind-arrow",[=](QPainter &p){
                if (!windValid()) return;
                if (windIndicator=="outline") {
                    p.drawPolygon(NaviWindIndicatorGeometry::outline(center,radius,d,windSpec));
                    return;
                }
                p.setPen(Qt::NoPen);p.setBrush(Qt::black);
                if (windIndicator=="pennant") {
                    p.drawPolygon(NaviWindIndicatorGeometry::pennantTriangle(center,radius,d,windSpec));
                    p.drawPolygon(NaviWindIndicatorGeometry::pennantTail(center,radius,d,windSpec));
                    return;
                }
                p.drawPolygon(triangle);
            });
            if (advanceSuppression) for (int i=0;i<4;++i) {
                if (!windValid()) hidden[i]=false;
                else {
                    const int d2=distanceSquared(result.candidates[i],wind);
                    if (d2<=4) hidden[i]=true;
                    else if (d2>16) hidden[i]=false;
                }
            }
            for (int i=0;i<4;++i) if (!hidden[i] && !result.candidates[i].points.isEmpty())
                result.layers<<result.candidates[i];
            add("circle",[=](QPainter &p){p.drawEllipse(center,radius,radius);});
            result.fullCircle=result.layers.last().im;
            QImage circle=result.fullCircle;
            // Cut only the circle layer. Visible actual letter ink determines gaps.
            for (int y=0;y<circle.height();++y) for (int x=0;x<circle.width();++x) if (ink(circle,x,y)) {
                bool cut=false;
                for (const auto &l:result.layers) {
                    if (!l.name.startsWith("cardinal-")) continue;
                    for (int dy=-3;dy<=3&&!cut;++dy) for (int dx=-3;dx<=3;++dx)
                        if (dx*dx+dy*dy<=9 && l.im.rect().contains(x+dx,y+dy) && ink(l.im,x+dx,y+dy)) {cut=true;break;}
                }
                if (cut) circle.setPixel(x,y,qRgb(255,255,255));
            }
            result.layers.last()=makeLayer("circle",circle);
            add("aircraft",[=](QPainter &p){
                if (centerSymbol!="current") {
                    // Preserve each reference's size and placement relative to its compass circle.
                    p.translate(center);
                    const bool aircraft=centerSymbol=="aircraft";
                    p.scale(radius/(aircraft?420.:159.),radius/(aircraft?420.:159.));
                    p.translate(aircraft?-723.:-352.,aircraft?-524.:-240.);
                    p.setPen(Qt::NoPen);p.setBrush(Qt::black);
                    p.drawPath(aircraft?NaviCenterSymbolGeometry::aircraft():NaviCenterSymbolGeometry::compass0());
                    return;
                }
                QPolygonF shape;
                for(QPointF q:{QPointF(0,-7),{1.4,-2},{7.5,1},{7.5,3},{1.4,1},{1.4,4},{4,5.5},{4,7},{0,5.5},{-4,7},{-4,5.5},{-1.4,4},{-1.4,1},{-7.5,3},{-7.5,1},{-1.4,-2}}) shape<<center+q*k;
                p.setPen(Qt::NoPen);p.setBrush(Qt::black);p.drawPolygon(shape);
            });
            const double rawR=31.5*k,optR=26*k,liftR=0.70*radius;
            if (rawValid()) add("raw-waypoint",[=](QPainter &p){
                p.setPen(Qt::NoPen);p.setBrush(Qt::black);
                p.drawEllipse(center+ray(input.rawWaypoint-input.track)*rawR,2.25*k,2.25*k);
            });
            const double depth=(aligned?5:3)*k,half=(aligned?7:4)*k;
            if (optimizedValid()) add("optimized-waypoint",[=](QPainter &p){
                QPointF d=ray(input.optimizedWaypoint-input.track),t(-d.y(),d.x()),tip=center+d*optR,tail=center+d*(optR-depth);
                p.setPen(QPen(Qt::black,2,Qt::SolidLine,Qt::SquareCap,Qt::MiterJoin));
                p.drawLine(tail+t*half,tip);p.drawLine(tip,tail-t*half);
            });
            if (trackValid() && input.lastLiftValid && drawableAngle(input.lastLift-input.track)) {
                add("last-lift-enclosure",[=](QPainter &p){p.drawEllipse(center+ray(input.lastLift-input.track)*liftR,5*k,5*k);});
                const Sprite glyph=text("T",qRound(7*k));
                if (!glyph.image.isNull()) add("last-lift-glyph",[=](QPainter &p){
                    QPointF c=center+ray(input.lastLift-input.track)*liftR;
                    p.drawImage(qRound(c.x()-(glyph.image.width()-1)/2.),qRound(c.y()-(glyph.image.height()-1)/2.),glyph.image);
                });
            }
            if (windValid()) result.layers<<wind;
            if (windValid() && !windIndicator.isEmpty()) {
                // Same source, unit, format and bounds as W SPD; horizontal digits.
                const int numberH=side==150?10:12;
                const Sprite number=windSpeedNumber(numberH,side==150?20:24);
                if (!number.image.isNull()) {
                    const QPointF tip=NaviWindIndicatorGeometry::tip(center,radius,d,windSpec,windIndicator=="pennant");
                    const int w=number.image.width(),h=number.image.height();
                    const QPointF anchor=NaviWindIndicatorGeometry::numberCenter(tip,d,windSpec,w,h);
                    // Avoid other ink where possible: nudge sideways, else keep the anchor.
                    Layer chosen;
                    for (double shift:{0.,1.,-1.,2.,-2.}) {
                        const QPointF c=anchor+t*shift*(h+2);
                        const int x=qRound(c.x()-(w-1)/2.),y=qRound(c.y()-(h-1)/2.);
                        Layer candidate=paint("wind-speed-tip",[=](QPainter &p){p.drawImage(x,y,number.image);});
                        if (shift==0.) chosen=candidate;
                        bool clear=true;
                        // The tip clearance is geometric; test all other ink.
                        for (const auto &l:result.layers)
                            if (l.name!="wind-arrow" && distanceSquared(candidate,l)<=2) {clear=false;break;}
                        if (clear) {chosen=candidate;break;}
                    }
                    result.layers<<chosen;
                }
            }
        }
        if (showSpeed) {
            const int captionH=side==150?9:10,numberH=side==150?10:12;
            const QString label=speedUnit==WindSpeedUnit::Knots ? "W kts"
                : speedUnit==WindSpeedUnit::Mph ? "W mph" : "W SPD";
            const Sprite caption=text(label,captionH);
            if (!caption.image.isNull())
                add("label-wspd",[=](QPainter &p){p.drawImage(side-caption.image.width(),0,caption.image);});
            const Sprite number=windSpeedNumber(numberH,side==150?20:24);
            if (!number.image.isNull()) {
                const int captionHeight=caption.image.isNull()?captionH:caption.image.height();
                add("value-wspd",[=](QPainter &p){p.drawImage(side-number.image.width(),captionHeight+1,number.image);});
            }
        }
        // G6 black-mask union, extended with per-layer COL-6 colour resolution.
        // Opaque white layer rectangles never erase ink; only active layer points write.
        for (const auto &layer:result.layers) {
            const QRgb px = layerColor(layer.name);
            for (QPoint point:layer.points)
                result.composite.setPixel(point,px);
        }
        return result;
    }
    void rebuild(bool advanceSuppression)
    {
        diagnostic=Diagnostics{}; diagnostic.fontAvailable=face.isValid();
        diagnostic.windSpeedUnitFallback=unitFallback;
        diagnostic.invalidNumericInput=(input.trackValid&&!drawableAngle(input.track))
            || (input.rawWaypointValid&&!drawableAngle(input.rawWaypoint-input.track))
            || (input.optimizedWaypointValid&&!drawableAngle(input.optimizedWaypoint-input.track))
            || (input.lastLiftValid&&!drawableAngle(input.lastLift-input.track))
            || (input.windFromValid&&!drawableAngle(input.windFrom-input.track))
            || (input.windSpeedValid&&(!std::isfinite(input.windSpeedMps)||input.windSpeedMps<0));
        frame=draw(0,advanceSuppression).composite;
    }
};

Navi::Navi(FixedSize size, QWidget *parent):BasicUiElement(parent),d(new Private(size))
{
    const auto config=configuration(size);
    QWidget::setFixedSize(config.side,config.side);
    d->rebuild(true);
}
Navi::~Navi()=default;
bool Navi::supportsSize(const QSize &size)
{ return size.width()==size.height() && (size.width()==150 || size.width()==175); }
Navi::FixedSize Navi::fixedSizeSelection() const { return d->size; }
bool Navi::setFixedSizeSelection(FixedSize size)
{
    if (size!=FixedSize::Px150 && size!=FixedSize::Px175) return false;
    if (size==d->size) return true;
    d->size=size; d->hidden.fill(false);
    const auto config=configuration(size); QWidget::setFixedSize(config.side,config.side);
    d->rebuild(true); update(); return true;
}
bool Navi::supportsCenterSymbol(const QString &symbol)
{ return symbol=="current" || symbol=="aircraft" || symbol=="compass0"; }
QString Navi::centerSymbol() const { return d->centerSymbol; }
void Navi::setCenterSymbol(const QString &symbol)
{
    if (!supportsCenterSymbol(symbol) || symbol==d->centerSymbol) return;
    d->centerSymbol=symbol; d->rebuild(false); update(); // Preserve navigation history.
}
bool Navi::supportsWindIndicator(const QString &indicator)
{ return indicator=="outline" || indicator=="pennant"; }
QString Navi::windIndicator() const { return d->windIndicator; }
void Navi::setWindIndicator(const QString &indicator)
{
    if ((!indicator.isEmpty() && !supportsWindIndicator(indicator)) || indicator==d->windIndicator) return;
    d->windIndicator=indicator; d->hidden.fill(false);
    d->rebuild(true); update(); // Re-evaluate cardinal suppression; waypoint alignment is untouched.
}
bool Navi::showWindSpeed() const { return d->showSpeed; }
void Navi::setShowWindSpeed(bool show)
{
    if (show==d->showSpeed) return;
    d->showSpeed=show; d->rebuild(false); update();
}
Navi::WindSpeedUnit Navi::windSpeedUnit() const { return d->speedUnit; }
void Navi::setWindSpeedUnit(WindSpeedUnit unit, bool preferenceFallback)
{
    if (unit!=WindSpeedUnit::Kmh && unit!=WindSpeedUnit::Knots && unit!=WindSpeedUnit::Mph) {
        unit=WindSpeedUnit::Kmh; preferenceFallback=true;
    }
    if (d->speedUnit==unit && d->unitFallback==preferenceFallback) return;
    d->speedUnit=unit; d->unitFallback=preferenceFallback;
    d->rebuild(false); update(); // Neither navigation latch advances.
}
void Navi::setIndicatorColours(const UiElementDescriptor &descriptor)
{
    if (d->waypointColor == descriptor.waypointColor
        && d->optimizedColor == descriptor.optimizedColor
        && d->thermalColor == descriptor.thermalColor
        && d->windColor == descriptor.windColor
        && d->gliderColor == descriptor.gliderColor
        && d->colourPanel == descriptor.colourPanel
        && d->colorMode == descriptor.colorMode)
        return;
    d->waypointColor = descriptor.waypointColor;
    d->optimizedColor = descriptor.optimizedColor;
    d->thermalColor = descriptor.thermalColor;
    d->windColor = descriptor.windColor;
    d->gliderColor = descriptor.gliderColor;
    d->colourPanel = descriptor.colourPanel;
    d->colorMode = descriptor.colorMode;
    d->rebuild(false); update();
}
Navi::Snapshot Navi::snapshot() const { return d->input; }
void Navi::setSnapshot(const Snapshot &snapshot)
{
    if (sameSnapshot(snapshot,d->input)) return;
    if (snapshot.sourceGeneration!=d->input.sourceGeneration) d->clearHistory();
    d->input=snapshot; d->updateAlignment(); d->rebuild(true); update();
}
void Navi::resetState() { d->clearHistory(); d->updateAlignment(); d->rebuild(true); update(); }
Navi::Diagnostics Navi::diagnostics() const { return d->diagnostic; }
void Navi::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this); painter.setRenderHint(QPainter::Antialiasing,false);
    painter.setRenderHint(QPainter::TextAntialiasing,false); painter.drawImage(0,0,d->frame);
}
void Navi::resizeEvent(QResizeEvent *event)
{
    Q_UNUSED(event)
    const auto config=configuration(d->size);
    if (size()!=QSize(config.side,config.side) || minimumSize()!=QSize(config.side,config.side)
        || maximumSize()!=QSize(config.side,config.side))
        QWidget::setFixedSize(config.side,config.side);
}
#ifdef NAVI_TESTING
Navi::TestFrame Navi::captureForTest()
{
    const auto previous=d->diagnostic; const auto frame=d->draw(32,false); d->diagnostic=previous;
    TestFrame result; result.native=d->frame;result.overscan=frame.composite;result.fullCircle=frame.fullCircle;
    for (const auto &layer:frame.layers) result.layers.insert(layer.name,layer.im);
    for (const auto &layer:frame.candidates) result.candidates.insert(layer.name,layer.im);
    result.hidden=d->hidden;result.aligned=d->aligned;result.spriteCacheEntries=d->sprites.size();return result;
}
void Navi::restoreHistoryForTest(bool aligned,const QString &target,const std::array<bool,4> &hidden,quint64 generation)
{ d->aligned=aligned;d->target=target;d->hidden=hidden;d->input.sourceGeneration=generation; }
#endif
