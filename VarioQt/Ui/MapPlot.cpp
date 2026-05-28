#include "MapPlot.h"

#include <QPainter>
#include <QImageReader>

#include "Maps/MapUtils.h"
#include "Avionics/AircraftManager.h"

MapPlot::MapPlot(UiElementDescriptor uiDescriptor, QWidget *parent) : BasicUiElement(parent)
{
    mUiElementDescriptor = uiDescriptor;
    move(mUiElementDescriptor.possition);
    resize(uiDescriptor.with,mUiElementDescriptor.height);

    connect(&AircraftManager::instance().aircraft,&Aircraft::coordChanged,this,&MapPlot::setCenter);
    connect(&AircraftManager::instance().aircraft,&Aircraft::courseChanged,this,&MapPlot::setHeading);

    mapCenter = AircraftManager::instance().aircraft.coord();

    zoomLevel = mUiElementDescriptor.extra1.toInt();
    if(zoomLevel<8)zoomLevel=8;
    if(zoomLevel>12)zoomLevel=12;
    openDatabase();

    startTimer(200);
    update();
}

void MapPlot::timerEvent(QTimerEvent *event)
{
    Q_UNUSED ( event )
    update();
}

void MapPlot::paintEvent(QPaintEvent *event)
{
    Q_UNUSED ( event )
    QString map = mSettings.mapName();
    if(map != mapNameSettings){
        mapNameSettings = map;
        openDatabase();
    }

    QPainter painter(this);
    painter.fillRect(0, 0, width(), height(), Qt::white);

    //get center tile x/y
    int xTile = MapUtils::long2TileX(mapCenter.getLon().toDouble(),zoomLevel);
    int yTile = MapUtils::lat2TileY(mapCenter.getLat().toDouble(),zoomLevel);

    int xTilePixel = MapUtils::long2TilePixelX(mapCenter.getLon().toDouble(),zoomLevel);
    int yTilePixel = MapUtils::lat2TilePixelY(mapCenter.getLat().toDouble(),zoomLevel);

    int xOffset = width()/2 - xTilePixel;
    int yOffset = height()/2 - yTilePixel;

    QByteArray data;

    if(xTile != loadedXTile || yTile != loadedYtile || !querySuccesfull){

        querySuccesfull = true;

        data = getTileData(xTile-1,yTile-1);
        qDebug() << "=== Tile loading debug ===";
        qDebug() << "data.count():" << data.count();

        if(data.count()>20)
        {
            qDebug() << "✓ Data count > 20, attempting to load image";

            tile1 = QImage::fromData(data,"PNG");

            qDebug() << "tile1.isNull():" << tile1.isNull();
            qDebug() << "tile1.size():" << tile1.size();
            qDebug() << "tile1.width():" << tile1.width();
            qDebug() << "tile1.height():" << tile1.height();
            qDebug() << "tile1.format():" << tile1.format();

            if (!tile1.isNull()) {
                qDebug() << "✓ Image loaded successfully, drawing...";
                drawTile(tile1, xOffset-256, yOffset-256);
                qDebug() << "✓ drawTile completed";
            } else {
                qDebug() << "✗ QImage::fromData returned NULL image!";
                qDebug() << "Supported image formats:" << QImageReader::supportedImageFormats();
            }
        } else {
            qDebug() << "✗ Data count too small:" << data.count();
        }

        data = getTileData(xTile,yTile-1);
        if(data.count()>20)
        {
            tile2 = QImage::fromData(data,"PNG");
            drawTile(tile2,xOffset,yOffset-256);
        }

        data = getTileData(xTile+1,yTile-1);
        if(data.count()>20)
        {
            tile3 = QImage::fromData(data,"PNG");
            drawTile(tile3,xOffset+256,yOffset-256);
        }

        data = getTileData(xTile-1,yTile);
        if(data.count()>20)
        {
            tile4 = QImage::fromData(data,"PNG");
            drawTile(tile4,xOffset-256,yOffset);
        }

        data = getTileData(xTile,yTile);
        if(data.count()>20)
        {
            tile5 = QImage::fromData(data,"PNG");
            drawTile(tile5,xOffset,yOffset);
        }

        data = getTileData(xTile+1,yTile);
        if(data.count()>20)
        {
            tile6 = QImage::fromData(data,"PNG");
            drawTile(tile6,xOffset+256,yOffset);
        }

        data = getTileData(xTile-1,yTile+1);
        if(data.count()>20)
        {
            tile7 = QImage::fromData(data,"PNG");
            drawTile(tile7,xOffset-256,yOffset+256);
        }

        data = getTileData(xTile,yTile+1);
        if(data.count()>20)
        {
            tile8 = QImage::fromData(data,"PNG");
            drawTile(tile8,xOffset,yOffset+256);
        }

        data = getTileData(xTile+1,yTile+1);
        if(data.count()>20)
        {
            tile9 = QImage::fromData(data,"PNG");
            drawTile(tile9,xOffset+256,yOffset+256);
        }

        loadedXTile = xTile;
        loadedYtile = yTile;

    } else {

        //tiles are already  loaded from database
        drawTile(tile1,xOffset-256,yOffset-256);
        drawTile(tile2,xOffset,yOffset-256);
        drawTile(tile3,xOffset+256,yOffset-256);
        drawTile(tile4,xOffset-256,yOffset);
        drawTile(tile5,xOffset,yOffset);
        drawTile(tile6,xOffset+256,yOffset);
        drawTile(tile7,xOffset-256,yOffset+256);
        drawTile(tile8,xOffset,yOffset+256);
        drawTile(tile9,xOffset+256,yOffset+256);

    }

    QPainter painter2(this);
    int _xc = width() / 2;
    int _yc = height() / 2;

    int h1 = 6, h2 = 2, h3 = 6, wd = 5;
    //int h1 = 5, h2 = 3, h3 = 5, wd = 3;
    QPoint arrPts[] { {_xc, _yc-h1}, {_xc-wd, _yc+h3}, {_xc, _yc+h2}, {_xc+wd, _yc+h3} };

    float angleRad = heading.value();

    for  (QPoint &pt : arrPts) {
        qreal oldX = qreal(pt.x() - _xc);
        qreal oldY = qreal(pt.y() - _yc);

        int x = int(oldX * qCos(angleRad) - oldY * qSin(angleRad));
        int y = int(oldY * qCos(angleRad) + oldX * qSin(angleRad));

        pt.setX(x + _xc);
        pt.setY(y + _yc);
    }
    painter2.setBrush(Qt::white);
    painter2.drawEllipse(QPoint(width()/2,height()/2),9,9);


    painter2.setPen(QPen(QBrush("black"),2));
    painter2.drawPolygon(arrPts, 4);

    if(gotFocus)
    {
        painter2.fillRect(width()-20,10,10,10,QBrush("black"));
        painter2.setPen(QColor("white"));
        painter2.drawText(width()-18,18,"F");
    }
}

void MapPlot::drawTile(QImage tile, int x, int y)
{
    if(tile.isNull())
        return;
    QPainter painter(this);
    tile = tile.convertToFormat(QImage::Format_RGB888);
    uchar *bits = tile.bits();

    bool showWoods = mSettings.showWoods();


    for(int i=0;i<256;i++)
    {
        if(i+y>0 && i+y<=height())
        {
            for(int j=0;j<256;j++)
            {
                if(j+x>0 && j+x<=width())
                {
                    if(highContrast)
                    {
                        if(bits[(256*i+j)*3]<200 && bits[(256*i+j)*3+1]<200 && bits[(256*i+j)*3+2]<200)
                        {
                            painter.drawPoint(j+x,i+y);
                        }
                    }
                    else
                    {
                        if(bits[(256*i+j)*3]<100 && bits[(256*i+j)*3+1]<100 && bits[(256*i+j)*3+2]<100)
                        {
                            painter.drawPoint(j+x,i+y);
                        }
                    }
                    if(showWoods == true)
                    {
                        if(bits[(256*i+j)*3]<10 && bits[(256*i+j)*3+1]>100 && bits[(256*i+j)*3+2]<10)
                        {
                            painter.drawPoint(j+x,i+y);
                        }
                    }
                    if(bits[(256*i+j)*3]>55 && bits[(256*i+j)*3+1]<55 && bits[(256*i+j)*3+2]<55)
                    {
                        if(i%2 == 0 || j%2 == 0)painter.drawPoint(j+x,i+y);
                    }
                    if(bits[(256*i+j)*3]<55 && bits[(256*i+j)*3+1]<55 && bits[(256*i+j)*3+2]>55)
                    {
                        if((i+j)%2==0)painter.drawPoint(j+x,i+y);
                    }
                }
            }
        }
    }
}

QByteArray MapPlot::getTileData(int x, int y)
{
    QByteArray data;

    y = flipY(zoomLevel,y);

    qDebug()<<"mapName "<<mapName;
    QSqlDatabase databaseLoc = QSqlDatabase::database(mapName);
    QSqlQuery query(mapName,databaseLoc);
    query.prepare("SELECT tile_data FROM tiles WHERE zoom_level = :zoom AND tile_column = :column AND tile_row = :row");
    query.bindValue(":zoom", zoomLevel);
    query.bindValue(":column", x);
    query.bindValue(":row", y);

    qDebug()<<query.lastQuery();
    qDebug() << "Bound values:" << query.boundValues();

    if (query.exec()) {
        query.first();
        if(query.isValid())
        {
            data = query.value(0).toByteArray();
            return data;
        }
    }

    //if we are here no data was returned and we have to slect a database to be used
    foreach (QString mapNameToTry, mapNames) {
        QSqlDatabase databaseLoc = QSqlDatabase::database(mapNameToTry);
        QSqlQuery query(mapNameToTry,databaseLoc);

        if(!databaseLoc.isOpen())
        {
            continue;
        }

        query.prepare("SELECT tile_data FROM tiles WHERE zoom_level = :zoom AND tile_column = :column AND tile_row = :row");
        query.bindValue(":zoom", zoomLevel);
        query.bindValue(":column", x);
        query.bindValue(":row", y);
        qDebug()<<"mapName to try "<<mapNameToTry;

        if (query.exec()) {
            qDebug()<<"exec complete on "<<mapNameToTry;
            query.first();
            if(query.isValid())
            {
                data = query.value(0).toByteArray();
                //save new map name
                mapName = mapNameToTry;
                qDebug()<<"mapName "<<mapName;
                return data;
            }
        }
        qDebug()<<"mapName invalid"<<mapNameToTry;
    }

    querySuccesfull = false;
    return data;
}

int MapPlot::flipY(int zoom, int y)
{
    return (pow(2,zoom) -1) - y;
}

void MapPlot::openDatabase()
{
    QDir mapDir("maps");
    if(mapNameSettings == "AUTO"){
        mapNames.clear();
        mapNames = mapDir.entryList(QStringList() << "*.mbtiles",QDir::Files);
    }
    else
    {
        mapNames.clear();
        mapNames.append(mapNameSettings + ".mbtiles");
    }

    foreach (mapName, mapNames) {
        QString path = QString("maps/")+mapName;
        if(!QFileInfo::exists(path))continue;
        databaseGlobal = QSqlDatabase::addDatabase("QSQLITE", mapName);
        databaseGlobal.setDatabaseName(path);
        if (!databaseGlobal.open()) {
            qDebug() << databaseGlobal.lastError().text();
        } else {
            qDebug() << "Using map database" << path;
        }
    }
    mapName = "default";
}

void MapPlot::setHeading(Angle h)
{
    heading = h;
}

void MapPlot::setCenter(Coord coord)
{
    mapCenter = coord;
}

void MapPlot::focus()
{
    gotFocus = true;
    update();
}

void MapPlot::unfocus()
{
    gotFocus = false;
    update();
}

void MapPlot::shortPress(int btn)
{
    if(gotFocus)
    {
        if(btn == 1)
        {
            //zoom in
            if(zoomLevel < 12)zoomLevel++;
        }
        if(btn == 2)
        {
            //zoom out
            if(zoomLevel > 8)zoomLevel--;
        }
        update();
    }
}
